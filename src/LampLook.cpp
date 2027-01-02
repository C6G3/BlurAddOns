#include "LampLook.hpp"

#include "Guard.hpp"
#include "Log.hpp"
#include "game/Models.hpp"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <span>
#include <utility>
#include <vector>

namespace addon {
namespace {

/// A place on the picture of a lamp, and how much of the picture is around it on this lamp.
struct Spot {
    float u, v, size;
};

struct Known {
    std::vector<Spot> spots;                        ///< empty: nobody can say how it looks
    const blur::Model::Picture* picture = nullptr;  ///< where the 3D model has it
    bool isGlowing = false;                         ///< its fourth number says how much of it shines
    const IDirect3DTexture9* seen = nullptr;        ///< for this one `look` is right, as long as it isn't live
    std::optional<LampLook> look;
};
std::map<const blur::Element*, Known> g_known;

float fromHalf(std::uint16_t half)
{
    const int exponent = half >> 10 & 31, share = half & 1023;
    const float value = exponent == 0 ? std::ldexp(static_cast<float>(share), -24) : std::ldexp(1 + static_cast<float>(share) / 1024, exponent - 15);
    return (half & 0x8000) != 0 ? -value : value;
}

template <class T>
T valueAt(const std::byte* from)
{
    T value;
    std::memcpy(&value, from, sizeof(T));
    return value;
}

// Where the lamp is on its picture ----------------------------------------------------------------------

/// The material of a lamp: its picture, and where a corner says which place of it it shows.
struct Material {
    const blur::Model::Picture* picture = nullptr;
    std::size_t place = 0; ///< in a corner, in bytes
    bool isGlowing = false;
};

Material materialOf(const blur::Model& model, std::uint32_t values)
{
    if (values >> 28 != 0)
        return {};
    const blur::MaterialValues& own = model.values[values];
    const blur::MaterialKind& kind = model.kinds[own.kind & 0x7FF];
    std::vector<const blur::Model::Picture*> pictures;
    for (const blur::MaterialInput& input : std::span(kind.inputs, static_cast<std::size_t>(std::clamp(kind.count, 0, 64))))
        if (input.type == blur::MaterialInput::kPicture)
            pictures.push_back(&model.pictures[valueAt<std::uint32_t>(own.data + input.offset)]);
    // veh_Light has four: off, on, and both broken. What is on has a place of its own, the second one in a corner. All others show their first picture.
    constexpr std::size_t kOfLight = 4, kFirstPlace = 12, kSecondPlace = 16;
    if (pictures.size() >= kOfLight)
        return {pictures[1], kSecondPlace, false};
    return pictures.empty() ? Material{} : Material{pictures[0], kFirstPlace, true};
}

/// Lets go of a buffer at the end of a block.
template <class Buffer>
struct Locked {
    Buffer* buffer = nullptr;
    const std::byte* data = nullptr;

    Locked(Buffer* of, std::uint32_t from, std::uint32_t size) : buffer(of)
    {
        void* there = nullptr;
        if (buffer != nullptr && SUCCEEDED(buffer->Lock(from, size, &there, D3DLOCK_READONLY)))
            data = static_cast<const std::byte*>(there);
    }
    ~Locked()
    {
        if (data != nullptr)
            buffer->Unlock();
    }
    Locked(const Locked&) = delete;
    Locked& operator=(const Locked&) = delete;
};

/// The triangles of a piece that show most of the picture, each as the place in its middle. (How big they are on the car isn't in here: the places of the
/// corners belong to each car, because a crash moves them.)
std::vector<Spot> spotsOf(const blur::Model& model, const blur::Piece& piece, const blur::PieceRange& range, const blur::PieceStream& stream, std::size_t place)
{
    constexpr std::size_t kMost = 24;
    constexpr std::uint32_t kMostIndices = 30000;
    const blur::Model::VertexBuffer& buffer = model.vertexBuffers[stream.buffer];
    IDirect3DIndexBuffer9* const* const indexBuffer = model.indexBuffers[piece.indices];
    D3DINDEXBUFFER_DESC kind{};
    if (buffer.buffer == nullptr || indexBuffer == nullptr || *indexBuffer == nullptr || FAILED((*indexBuffer)->GetDesc(&kind)) || kind.Format != D3DFMT_INDEX16 || buffer.stride < place + 4)
        return {};
    const std::uint32_t count = std::min(range.indexCount, kMostIndices) / 3 * 3;
    const Locked indices(*indexBuffer, range.firstIndex * 2, count * 2);
    const Locked corners(*buffer.buffer, stream.offset + range.leastVertex * buffer.stride, range.vertexCount * buffer.stride);
    if (indices.data == nullptr || corners.data == nullptr)
        return {};
    std::vector<Spot> spots;
    for (std::uint32_t i = 0; i < count; i += 3) {
        float u[3]{}, v[3]{};
        bool isGood = true;
        for (std::uint32_t k = 0; k < 3; ++k) {
            const std::uint32_t index = valueAt<std::uint16_t>(indices.data + (i + k) * 2) - range.leastVertex;
            isGood = isGood && index < range.vertexCount;
            if (!isGood)
                break;
            const std::byte* const corner = corners.data + index * buffer.stride + place;
            u[k] = fromHalf(valueAt<std::uint16_t>(corner));
            v[k] = fromHalf(valueAt<std::uint16_t>(corner + 2));
        }
        constexpr float kPoint = 1e-7f; // all of it shows a single place, and has its colour
        const Spot spot{(u[0] + u[1] + u[2]) / 3, (v[0] + v[1] + v[2]) / 3, std::abs((u[1] - u[0]) * (v[2] - v[0]) - (u[2] - u[0]) * (v[1] - v[0])) / 2 + kPoint};
        if (isGood && std::isfinite(spot.size + spot.u + spot.v))
            spots.push_back(spot);
    }
    const auto end = spots.begin() + static_cast<std::ptrdiff_t>(std::min(spots.size(), kMost));
    std::ranges::partial_sort(spots, end, std::ranges::greater(), &Spot::size);
    spots.erase(end, spots.end());
    return spots;
}

Known meet(const blur::Part& part)
{
    Known known;
    const blur::Model* const model = static_cast<const blur::Mesh*>(part.mesh)->model;
    const int number = blur::elementNumber(part.element);
    if (model == nullptr || model->pieces == nullptr || model->pieceCount <= 0 || model->pieceCount > 0xFFFF)
        return known;
    for (const blur::Piece& piece : std::span(model->pieces, static_cast<std::size_t>(model->pieceCount))) {
        if (piece.element != number || piece.primitive != blur::Piece::kTriangles)
            continue;
        const std::span ranges(piece.ranges, static_cast<std::size_t>(std::clamp(piece.rangeCount, 0, 16)));
        const std::span streams(piece.streams, static_cast<std::size_t>(std::clamp(piece.streamCount, 0, 16)));
        const auto range = std::ranges::find_if(ranges, [](const blur::PieceRange& one) { return one.vertexCount > 0 && one.indexCount > 0; });
        const auto stream = std::ranges::find(streams, std::int16_t{0}, &blur::PieceStream::stream);
        if (range == ranges.end() || stream == streams.end())
            continue;
        const Material material = materialOf(*model, stream->values);
        if (material.picture == nullptr)
            continue;
        std::vector<Spot> spots = spotsOf(*model, piece, *range, *stream, material.place);
        if (!spots.empty() && (known.spots.empty() || !material.isGlowing)) // (the lamp itself, and not the glass in front of it)
            known = {std::move(spots), material.picture, material.isGlowing};
    }
    return known;
}

// What stands there -------------------------------------------------------------------------------------

struct Pixel {
    float red, green, blue, alpha;
};

Pixel from565(std::uint16_t colour) { return {static_cast<float>(colour >> 11) / 31, static_cast<float>(colour >> 5 & 63) / 63, static_cast<float>(colour & 31) / 31, 1}; }
Pixel mixed(const Pixel& a, const Pixel& b, float share)
{
    return {std::lerp(a.red, b.red, share), std::lerp(a.green, b.green, share), std::lerp(a.blue, b.blue, share), std::lerp(a.alpha, b.alpha, share)};
}

/// A pixel of a block of 4 x 4, as graphics cards pack them.
Pixel pixelOfBlock(const std::byte* block, D3DFORMAT format, UINT x, UINT y)
{
    float alpha = 1;
    const UINT number = y * 4 + x;
    if (format == D3DFMT_DXT3) {
        alpha = static_cast<float>(valueAt<std::uint64_t>(block) >> (4 * number) & 15) / 15;
    } else if (format == D3DFMT_DXT5) {
        const std::uint64_t all = valueAt<std::uint64_t>(block);
        const auto first = static_cast<float>(all & 255), second = static_cast<float>(all >> 8 & 255);
        const auto code = static_cast<int>(all >> (16 + 3 * number) & 7);
        const int steps = first > second ? 7 : 5;
        alpha = (code == 0 ? first : code == 1 ? second : code <= steps ? std::lerp(first, second, static_cast<float>(code - 1) / static_cast<float>(steps)) : code == 6 ? 0.0f : 255.0f) / 255;
    }
    const std::byte* const colours = block + (format == D3DFMT_DXT1 ? 0 : 8);
    const auto first = valueAt<std::uint16_t>(colours), second = valueAt<std::uint16_t>(colours + 2);
    const auto code = static_cast<int>(valueAt<std::uint32_t>(colours + 4) >> (2 * number) & 3);
    const Pixel one = from565(first), other = from565(second);
    const bool hasFour = format != D3DFMT_DXT1 || first > second;
    Pixel pixel = code == 0 ? one : code == 1 ? other : hasFour ? mixed(one, other, static_cast<float>(code - 1) / 3) : code == 2 ? mixed(one, other, 0.5f) : Pixel{0, 0, 0, 0};
    pixel.alpha *= alpha;
    return pixel;
}

/// The colour and the brightness of the places of a lamp in a picture, as the game shows them on it.
std::optional<LampLook> lookAt(IDirect3DTexture9& picture, const Known& lamp)
{
    constexpr UINT kSharp = 512; // pixels: in smaller copies, the colours of a few pixels have run into those beside them
    const DWORD levels = picture.GetLevelCount();
    DWORD level = 0;
    D3DSURFACE_DESC size{};
    while (SUCCEEDED(picture.GetLevelDesc(level, &size)) && size.Width > kSharp && level + 1 < levels)
        ++level;
    const bool isPlain = size.Format == D3DFMT_A8R8G8B8 || size.Format == D3DFMT_X8R8G8B8;
    const bool isPacked = size.Format == D3DFMT_DXT1 || size.Format == D3DFMT_DXT3 || size.Format == D3DFMT_DXT5;
    D3DLOCKED_RECT memory{};
    if (size.Width == 0 || size.Height == 0 || !(isPlain || isPacked) || FAILED(picture.LockRect(level, &memory, nullptr, D3DLOCK_READONLY | D3DLOCK_NO_DIRTY_UPDATE)))
        return std::nullopt;
    const auto* const pixels = static_cast<const std::byte*>(memory.pBits);
    const auto row = [&memory](UINT number) { return static_cast<std::ptrdiff_t>(number) * memory.Pitch; };
    constexpr float kGlow = 2; // the game shows what glows about twice as bright as its picture, and cuts off what is too much: orange becomes amber
    Colour light{}, seen{};
    float whole = 0;
    for (const Spot& spot : lamp.spots) {
        const auto at = [](float place, UINT all) { return std::min(static_cast<UINT>((place - std::floor(place)) * static_cast<float>(all)), all - 1); };
        const UINT x = at(spot.u, size.Width), y = at(spot.v, size.Height);
        Pixel pixel{};
        if (isPlain) {
            const auto colour = valueAt<std::uint32_t>(pixels + row(y) + static_cast<std::ptrdiff_t>(x) * 4);
            const auto part = [colour](int bits) { return static_cast<float>(colour >> bits & 255) / 255; };
            pixel = {part(16), part(8), part(0), size.Format == D3DFMT_A8R8G8B8 ? part(24) : 1};
        } else {
            pixel = pixelOfBlock(pixels + row(y / 4) + static_cast<std::ptrdiff_t>(x / 4) * (size.Format == D3DFMT_DXT1 ? 8 : 16), size.Format, x % 4, y % 4);
        }
        const float share = spot.size * (lamp.isGlowing ? pixel.alpha : 1);
        const Colour colour{pixel.red, pixel.green, pixel.blue};
        for (std::size_t i = 0; i < colour.size(); ++i) {
            const float shown = lamp.isGlowing ? std::min(colour[i] * kGlow, 1.0f) : colour[i];
            light[i] += colour[i] * colour[i] * share;
            seen[i] += shown * shown * share;
        }
        whole += spot.size;
    }
    picture.UnlockRect(level);

    constexpr float kFull = 2.5f; // a lamp is as bright as it gets long before all of its picture is white
    const float most = std::max({light[0], light[1], light[2]}) / std::max(whole, 1e-9f);
    LampLook look{.brightness = std::min(most * kFull, 1.0f), .isLive = (size.Usage & D3DUSAGE_AUTOGENMIPMAP) != 0};
    if (most > 1e-4f)
        look.colour = seen * (1 / std::max({seen[0], seen[1], seen[2]}));
    return look;
}

} // namespace

std::optional<LampLook> lookOf(const blur::Part& part)
{
    if (part.mesh == nullptr || part.element == nullptr)
        return std::nullopt;
    const auto [found, isNew] = g_known.try_emplace(part.element);
    Known& known = found->second;
    auto look = [&] {
        if (isNew)
            known = meet(part);
        IDirect3DTexture9* const picture = known.spots.empty() ? nullptr : known.picture->picture;
        if (picture == nullptr)
            known.look.reset();
        else if (picture != known.seen || (known.look && known.look->isLive))
            known.look = lookAt(*picture, known);
        known.seen = picture;
    };
    if (Crash crash; !runGuarded(look, crash)) {
        static bool s_isTold = false;
        if (!std::exchange(s_isTold, true))
            warning("The colour of a lamp can't be read ({}). Its flare and its light get a usual one.", crash.describe());
        known = {};
    }
    return known.look;
}

void forgetLooks() { g_known.clear(); }

} // namespace addon
