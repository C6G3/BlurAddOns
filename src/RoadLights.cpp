#include "RoadLights.hpp"

#include "AddOns.hpp"
#include "Device.hpp"
#include "FileTree.hpp"
#include "Guard.hpp"
#include "Hook.hpp"
#include "LampFlares.hpp"
#include "Log.hpp"
#include "game/Cars.hpp"
#include "game/RoadLights.hpp"

#include <windows.h>

#include <d3d9.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

namespace addon {
namespace {

// All of this belongs to the thread that moves the cars, which also draws them, but for these two.
std::mutex g_mutex;
std::vector<int> g_changed; ///< cars whose pictures may be others now

using Microsoft::WRL::ComPtr;

// Pictures ----------------------------------------------------------------------------------------------

/// What the game takes for a picture of its own: of that it only looks at the texture.
struct Slide {
    void* unknown00[2]{};
    IDirect3DBaseTexture9* texture = nullptr; // 08
    void* unknown0C[16]{};
};
static_assert(offsetof(Slide, texture) == 8);

struct Picture {
    ComPtr<IDirect3DTexture9> texture; ///< null: it can't be had
    Slide slide;
};
std::map<std::string, std::unique_ptr<Picture>> g_pictures; ///< by their name, and those of add-ons with the number of the car in front. Kept: lights point at them

/// Draws one: `lightAt` says how bright it is at a place, from -1 to 1 to the right and down.
ComPtr<IDirect3DTexture9> drawn(IDirect3DDevice9& graphics, const std::function<float(float x, float y)>& lightAt)
{
    constexpr UINT kSize = 128;
    ComPtr<IDirect3DTexture9> made;
    D3DLOCKED_RECT memory{};
    if (FAILED(graphics.CreateTexture(kSize, kSize, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &made, nullptr)) || FAILED(made->LockRect(0, &memory, nullptr, 0)))
        return nullptr;
    for (UINT row = 0; row < kSize; ++row)
        for (UINT column = 0; column < kSize; ++column) {
            const auto place = [](UINT pixel) { return (static_cast<float>(pixel) + 0.5f) * 2 / kSize - 1; };
            const auto level = static_cast<BYTE>(std::lround(std::clamp(lightAt(place(column), place(row)), 0.0f, 1.0f) * 255));
            reinterpret_cast<D3DCOLOR*>(static_cast<BYTE*>(memory.pBits) + row * static_cast<UINT>(memory.Pitch))[column] = D3DCOLOR_ARGB(255, level, level, level);
        }
    made->UnlockRect(0);
    return made;
}

float roundLight(float x, float y)
{
    const float inside = std::max(1 - x * x - y * y, 0.0f);
    return inside * inside;
}

/// Along the line it is even for a while, and then it fades to its ends as it does to its sides.
float stripLight(float x, float y)
{
    constexpr float kEven = 0.35f; // of its length
    const float beyond = std::max(std::abs(x) - kEven, 0.0f) / (1 - kEven), inside = std::clamp(1 - std::sqrt(beyond * beyond + y * y), 0.0f, 1.0f);
    const float soft = inside * inside * (3 - 2 * inside);
    return std::pow(soft, 1.7f);
}

/// A light goes on beyond the border of its picture with what stands there, so that has to be black. What isn't solid lets no light through.
void blackenBorder(IDirect3DTexture9& texture, UINT width, UINT height)
{
    D3DLOCKED_RECT memory{};
    if (FAILED(texture.LockRect(0, &memory, nullptr, 0)))
        return;
    for (UINT row = 0; row < height; ++row)
        for (UINT column = 0; column < width; ++column) {
            BYTE* const pixel = static_cast<BYTE*>(memory.pBits) + row * static_cast<UINT>(memory.Pitch) + column * 4;
            const bool isBorder = row == 0 || column == 0 || row == height - 1 || column == width - 1;
            for (int part = 0; part < 3; ++part)
                pixel[part] = isBorder ? BYTE{0} : static_cast<BYTE>(pixel[part] * pixel[3] / 255);
        }
    texture.UnlockRect(0);
}

/// The game has this library with it, and it knows every common kind of picture.
ComPtr<IDirect3DTexture9> read(IDirect3DDevice9& graphics, const std::vector<char>& file)
{
    using Load = HRESULT(WINAPI*)(IDirect3DDevice9*, const void*, UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, DWORD, DWORD, D3DCOLOR, void*, PALETTEENTRY*, IDirect3DTexture9**);
    constexpr UINT kAsInFile = static_cast<UINT>(-1);
    constexpr DWORD kUsual = static_cast<DWORD>(-1);
    const HMODULE library = GetModuleHandleW(L"d3dx9_42.dll");
    const auto load = library != nullptr ? reinterpret_cast<Load>(GetProcAddress(library, "D3DXCreateTextureFromFileInMemoryEx")) : nullptr;
    ComPtr<IDirect3DTexture9> made;
    D3DSURFACE_DESC size{};
    if (load == nullptr || FAILED(load(&graphics, file.data(), static_cast<UINT>(file.size()), kAsInFile, kAsInFile, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, kUsual, kUsual, 0, nullptr, nullptr, &made))
        || FAILED(made->GetLevelDesc(0, &size)))
        return nullptr;
    blackenBorder(*made.Get(), size.Width, size.Height);
    return made;
}

ComPtr<IDirect3DTexture9> ofAddOn(IDirect3DDevice9& graphics, int car, const std::string& name)
{
    try {
        const auto tree = fileTree();
        const std::optional<std::string> place = tree->find(nameInTree(car), "cookies", name);
        const std::optional<std::vector<char>> file = place ? tree->read(*place) : std::nullopt;
        if (ComPtr<IDirect3DTexture9> made = file ? read(graphics, *file) : nullptr)
            return made;
        warning("Car {}: {} {}. Its light is round instead.", car, name, file ? "is no picture that Windows can read" : "isn't in the folder cookies of the add-on");
    } catch (const std::exception& error) {
        warning("Car {}: {} can't be read: {}. Its light is round instead.", car, name, error.what());
    }
    return nullptr;
}

/// Null: that of the headlights.
const Picture* pictureCalled(const std::string& name, int car)
{
    const std::string letters = settings::lettersOf(name);
    if (letters == "game")
        return nullptr;
    const bool isRound = letters.empty() || letters == "round", isStrip = letters == "strip";
    const auto [place, isNew] = g_pictures.try_emplace(isRound ? "round" : isStrip ? "strip" : std::to_string(car) + "|" + name);
    if (isNew) {
        place->second = std::make_unique<Picture>();
        Picture& made = *place->second;
        if (IDirect3DDevice9* const graphics = gameDevice())
            made.texture = isRound ? drawn(*graphics, &roundLight) : isStrip ? drawn(*graphics, &stripLight) : ofAddOn(*graphics, car, name);
        made.slide.texture = made.texture.Get();
    }
    const Picture& found = *place->second;
    return found.texture == nullptr && !isRound ? pictureCalled("round", car) : &found;
}

// Lights ------------------------------------------------------------------------------------------------

struct Made {
    blur::LightHandle handle;
    bool isRound = false;
};

/// A car, and what it throws.
struct Thrown {
    int number = 0;
    std::vector<Cookie> cookies;
    float below = 0;                      ///< how much light there is below it
    std::optional<Headlights> headlights; ///< nothing: as the game has them
};
std::map<const blur::CarParts*, Thrown> g_thrown;
std::map<const blur::Vehicle*, std::vector<Made>> g_made;
bool g_isBroken = false;

void(__fastcall* g_moveHeadlight)(const blur::Vehicle*, void*) = nullptr;
void(__fastcall* g_tidyUpCar)(const blur::Vehicle*, void*) = nullptr;

Frame inWorld(const Frame& car, const Frame& seat)
{
    const auto turned = [&car](const Vec3& way) { return car.right * way.x + car.up * way.y + car.forward * way.z; };
    return {turned(seat.right), turned(seat.up), turned(seat.forward), car.toWorld(seat.place)};
}

void place(blur::RoadLight& light, const Cookie& cookie, const Thrown& car, const blur::Vehicle& vehicle, const blur::RoadLight& headlight)
{
    constexpr float kSteady = 0.3f; // as the headlights in a place that is rather dark
    const float bright = blur::kHeadlightStrength * blur::brightnessOf(vehicle) * (cookie.isSteady ? kSteady : blur::headlightsOfPlace());
    const Frame seat = inWorld(vehicle.drawn->frame, cookie.seat);
    std::ranges::transform(cookie.light, light.colour, [bright](float part) { return part * bright; });
    light.seenWithin = headlight.seenWithin;
    light.unknown28 = headlight.unknown28;
    light.views = headlight.views;
    light.notOn = blur::RoadLight::kOnEverything;
    if (cookie.isRound) {
        blur::placeRound(light, seat.place, cookie.reach);
        return;
    }
    const Picture* const picture = pictureCalled(cookie.picture, car.number);
    light.kind = picture != nullptr ? blur::RoadLight::kPicture : blur::RoadLight::kPictures;
    light.picture = picture != nullptr ? &picture->slide : headlight.picture;
    blur::placeThrowing(light, seat, cookie.reach, cookie.width, cookie.height);
}

void shine(const blur::Vehicle& vehicle, const Thrown* car, const blur::RoadLight& headlight)
{
    static const std::vector<Cookie> s_none;
    const std::vector<Cookie>& wanted = car != nullptr ? car->cookies : s_none;
    std::vector<Made>& made = g_made[&vehicle];
    if (wanted.empty() && made.empty())
        return;
    void* const scene = blur::sceneOf(vehicle);
    while (made.size() > wanted.size()) {
        blur::dropLight(scene, made.back().handle, made.back().isRound);
        made.pop_back();
    }
    for (std::size_t i = 0; i < wanted.size(); ++i) {
        const bool isRound = wanted[i].isRound;
        if (i == made.size())
            made.push_back({blur::makeLight(scene, isRound), isRound});
        else if (made[i].isRound != isRound || !made[i].handle.isThere()) {
            blur::dropLight(scene, made[i].handle, made[i].isRound);
            made[i] = {blur::makeLight(scene, isRound), isRound};
        }
        if (made[i].handle.isThere()) // otherwise the game has no room for more
            place(*made[i].handle.light, wanted[i], *car, vehicle, headlight);
    }
}

void __fastcall onMoveHeadlight(const blur::Vehicle* vehicle, void* unused)
{
    g_moveHeadlight(vehicle, unused);
    if (g_isBroken || vehicle == nullptr || vehicle->drawn == nullptr)
        return;
    auto work = [vehicle] {
        constexpr float kShadowLeft = 0.15f; // the car would seem to float without any
        const auto found = g_thrown.find(blur::partsOf(*vehicle));
        const Thrown* const car = found != g_thrown.end() ? &found->second : nullptr;
        blur::setShadow(*vehicle, std::lerp(1.0f, kShadowLeft, car != nullptr ? car->below : 0));
        blur::RoadLight* const headlight = blur::headlightOf(*vehicle);
        if (headlight == nullptr)
            return;
        shine(*vehicle, car, *headlight);
        if (car == nullptr || !car->headlights)
            return;
        const Picture* const picture = pictureCalled(car->headlights->picture, car->number);
        headlight->kind = picture != nullptr ? blur::RoadLight::kPicture : blur::RoadLight::kPictures;
        if (picture != nullptr) // (the game puts its own there in every picture)
            headlight->picture = &picture->slide;
    };
    if (Crash crash; !runGuarded(work, crash)) {
        g_isBroken = true;
        failure("The light on the road went wrong ({}). There is only that of the headlights until the next start.", crash.describe());
    }
}

/// The car goes, and its lights with it: otherwise somebody else would get them.
void __fastcall onTidyUpCar(const blur::Vehicle* vehicle, void* unused)
{
    auto work = [vehicle] {
        dropLampFlares(*vehicle);
        const auto made = g_made.find(vehicle);
        if (made == g_made.end())
            return;
        void* const scene = made->second.empty() ? nullptr : blur::sceneOf(*vehicle);
        for (const Made& one : made->second)
            blur::dropLight(scene, one.handle, one.isRound);
        g_made.erase(made);
    };
    if (Crash crash; !g_isBroken && !runGuarded(work, crash)) {
        g_isBroken = true;
        failure("Putting out the light on the road went wrong ({}).", crash.describe());
    }
    g_tidyUpCar(vehicle, unused);
}

} // namespace

void throwCookies(const blur::CarParts& car, int number, std::vector<Cookie> cookies, float below)
{
    Thrown& thrown = g_thrown[&car];
    thrown.number = number;
    thrown.cookies = std::move(cookies);
    thrown.below = below;
}

Headlights usualHeadlights() { return {{0.7351f, 0.9073f, 1}, 20, 4, 20, 0.75f, "game"}; }

void changeHeadlights(const blur::CarParts& car, int number, const Headlights& wanted)
{
    Thrown& thrown = g_thrown[&car];
    if (thrown.headlights.value_or(usualHeadlights()) == wanted)
        return;
    thrown.number = number;
    thrown.headlights = wanted;
    blur::HeadlightNumbers& now = blur::headlightNumbersOf(car);
    std::ranges::copy(wanted.colour, now.colour);
    now.width = wanted.width;
    now.reach = wanted.reach;
    now.height = wanted.height;
    now.strength = wanted.strength;
}

void keepCookiesOf(const std::vector<const blur::CarParts*>& cars)
{
    std::erase_if(g_thrown, [&cars](const auto& one) { return std::ranges::find(cars, one.first) == cars.end(); });
    std::vector<int> changed;
    {
        const std::lock_guard lock(g_mutex);
        changed.swap(g_changed);
    }
    // A light may still point at the old picture until it is moved the next time. So that one stays, under a name that nobody asks for.
    static int s_old = 0;
    for (const int car : changed) {
        const std::string beginning = std::to_string(car) + "|";
        for (auto old = g_pictures.lower_bound(beginning); old != g_pictures.end() && old->first.starts_with(beginning); old = g_pictures.lower_bound(beginning)) {
            auto taken = g_pictures.extract(old);
            taken.key() = "|" + std::to_string(++s_old);
            g_pictures.insert(std::move(taken));
        }
    }
}

void forgetCookiePictures(int number)
{
    const std::lock_guard lock(g_mutex);
    g_changed.push_back(number);
}

bool hookRoadLights()
{
    return hook(blur::address::kMoveHeadlight, &onMoveHeadlight, g_moveHeadlight) && hook(blur::address::kTidyUpCar, &onTidyUpCar, g_tidyUpCar);
}

} // namespace addon
