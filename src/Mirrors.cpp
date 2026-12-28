#include "Mirrors.hpp"

#include "Device.hpp"
#include "Guard.hpp"
#include "Hook.hpp"
#include "Log.hpp"
#include "MirrorSetup.hpp"
#include "OwnSettings.hpp"
#include "game/Addresses.hpp"
#include "game/Mirror.hpp"
#include "game/Textures.hpp"

#include <windows.h>

#include <d3d9.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <format>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace addon {
namespace {

using Microsoft::WRL::ComPtr;

/// A mirror of an add-on car.
struct Wanted {
    int car;
    MirrorSetup setup;
};
std::mutex g_wantedMutex; ///< the game reads 3D models on a thread of its own
std::vector<Wanted> g_wanted;

/// A glass that the game has among its pictures now. Looked through thousands of times per picture, so there are few, and nobody waits for them.
struct Glass {
    std::atomic<IDirect3DTexture9*> still = nullptr; ///< the picture of the 3D model. Kept: so nothing else gets its address
    std::atomic<IDirect3DTexture9*> live = nullptr;  ///< what is drawn in its place
    std::atomic<float> brightness = 1;
    std::atomic<bool> isSeen = false;                ///< it has been drawn since the last look into the mirror
    int car = 0;                                     ///< with g_wantedMutex, as the texture
    std::string texture;
};
std::array<Glass, 12> g_glasses;
std::atomic<ULONGLONG> g_updated = 0; ///< when there was the last picture of what is behind the car

void(__fastcall* g_drawMirror)(blur::MirrorView*, void*, void*) = nullptr;

void release(std::atomic<IDirect3DTexture9*>& picture)
{
    if (IDirect3DTexture9* const old = picture.exchange(nullptr))
        old->Release();
}

/// A 3D model has been read. When one of its pictures is that of a mirror, its place is noted.
void meetTexture(const blur::Texture& texture)
{
    const std::string_view name = texture.name.get();
    const std::lock_guard lock(g_wantedMutex);
    const auto wanted = std::ranges::find(g_wanted, name, [](const Wanted& one) { return std::string_view(one.setup.texture); });
    if (wanted == g_wanted.end() || texture.picture == nullptr)
        return;
    auto glass = std::ranges::find(g_glasses, name, [](const Glass& one) { return std::string_view(one.texture); });
    if (glass == g_glasses.end())
        glass = std::ranges::find_if(g_glasses, [](const Glass& one) { return one.texture.empty(); });
    if (glass == g_glasses.end()) {
        warning("There are more than {} mirrors. \"{}\" keeps the picture of the 3D model.", g_glasses.size(), name);
        return;
    }
    glass->car = wanted->car;
    glass->texture = name;
    glass->brightness = wanted->setup.brightness;
    texture.picture->AddRef();
    if (IDirect3DTexture9* const before = glass->still.exchange(texture.picture))
        before->Release();
}

bool findGlass(IDirect3DBaseTexture9* picture, Instead& instead)
{
    constexpr ULONGLONG kStale = 500; // milliseconds without a picture: the game doesn't draw its mirror now
    for (Glass& glass : g_glasses) {
        if (glass.still.load(std::memory_order_relaxed) != picture)
            continue;
        glass.isSeen.store(true, std::memory_order_relaxed);
        IDirect3DTexture9* const live = glass.live;
        if (live == nullptr || GetTickCount64() - g_updated > kStale)
            return false;
        instead = {live, glass.brightness.load(std::memory_order_relaxed)};
        return true;
    }
    return false;
}

void letGoOfGlasses()
{
    for (Glass& glass : g_glasses)
        release(glass.live);
}

/// Somebody may be moving a mirror while he looks into it.
void readChanges()
{
    std::vector<int> cars;
    {
        const std::lock_guard lock(g_wantedMutex);
        for (const Glass& glass : g_glasses)
            if (glass.live != nullptr && std::ranges::find(cars, glass.car) == cars.end())
                cars.push_back(glass.car);
    }
    for (const int car : cars)
        readChangedSettings(car);
}

/// Copies its part of the picture for a glass. The first time, and when the picture has got another size, it needs a new place for it.
void update(Glass& glass, const MirrorSetup& setup, const blur::MirrorCamera& camera, IDirect3DDevice9& graphics, IDirect3DSurface9& whole, const D3DSURFACE_DESC& size)
{
    constexpr LONG kLeast = 8;
    const Cutting cut = cuttingFor(setup, camera.right / camera.distance, camera.top / camera.distance);
    const auto pixel = [](float share, UINT all) { return static_cast<LONG>(std::lround(share * static_cast<float>(all))); };
    RECT part{pixel(cut.left, size.Width), pixel(cut.top, size.Height), pixel(cut.right, size.Width), pixel(cut.bottom, size.Height)};
    if (part.right - part.left < kLeast || part.bottom - part.top < kLeast)
        return;
    IDirect3DTexture9* live = glass.live;
    D3DSURFACE_DESC has{};
    const auto width = static_cast<UINT>(part.right - part.left), height = static_cast<UINT>(part.bottom - part.top);
    if (live == nullptr || FAILED(live->GetLevelDesc(0, &has)) || has.Width != width || has.Height != height || has.Format != size.Format) {
        release(glass.live);
        ComPtr<IDirect3DTexture9> made;
        if (const HRESULT result = graphics.CreateTexture(width, height, 1, D3DUSAGE_RENDERTARGET, size.Format, D3DPOOL_DEFAULT, &made, nullptr); FAILED(result)) {
            warning("There is no room for a mirror of {} x {} (0x{:08X}).", width, height, static_cast<unsigned long>(result));
            return;
        }
        live = made.Get();
        ComPtr<IDirect3DSurface9> empty;
        if (SUCCEEDED(live->GetSurfaceLevel(0, &empty)))
            graphics.ColorFill(empty.Get(), nullptr, 0);
        glass.live = made.Detach();
    }
    ComPtr<IDirect3DSurface9> place;
    if (SUCCEEDED(live->GetSurfaceLevel(0, &place)))
        graphics.StretchRect(&whole, &part, place.Get(), nullptr, D3DTEXF_LINEAR);
    glass.brightness = setup.brightness;
}

void updateGlasses(const blur::MirrorView& view)
{
    IDirect3DDevice9* const graphics = gameDevice();
    if (graphics == nullptr || std::ranges::none_of(g_glasses, [](const Glass& glass) { return glass.still != nullptr; }) || !stepIntoDevice(*graphics))
        return; // no such car is there, or no way in
    if (std::ranges::none_of(g_glasses, [](const Glass& glass) { return glass.isSeen.load(); }))
        return;
    readChanges();
    const blur::MirrorCamera* const camera = view.camera;
    const blur::MirrorPicture* const picture = camera != nullptr ? camera->picture : nullptr;
    IDirect3DTexture9* const behind = picture != nullptr ? picture->frames[picture->shown].picture : nullptr;
    ComPtr<IDirect3DSurface9> whole;
    D3DSURFACE_DESC size{};
    if (behind == nullptr || !(camera->distance > 0) || FAILED(behind->GetSurfaceLevel(0, &whole)) || FAILED(whole->GetDesc(&size)))
        return;
    for (Glass& glass : g_glasses) {
        if (!glass.isSeen.exchange(false))
            continue;
        std::optional<MirrorSetup> setup;
        {
            const std::lock_guard lock(g_wantedMutex);
            const auto wanted = std::ranges::find_if(g_wanted, [&](const Wanted& one) { return one.car == glass.car && one.setup.texture == glass.texture; });
            if (wanted != g_wanted.end())
                setup = wanted->setup;
        }
        if (!setup)
            continue;
        const bool isFirst = glass.live == nullptr;
        update(glass, *setup, *camera, *graphics, *whole.Get(), size);
        if (isFirst && glass.live != nullptr)
            info("\"{}\" shows what is behind the car: a part of {} x {}, {:.0f} x {:.0f} degrees.", setup->texture, size.Width, size.Height,
                 2 * std::atan(camera->right / camera->distance) * 57.29578f, 2 * std::atan(camera->top / camera->distance) * 57.29578f);
    }
    g_updated = GetTickCount64();
}

void __fastcall onDrawMirror(blur::MirrorView* view, void* unused, void* player)
{
    static bool isBroken = false;
    g_drawMirror(view, unused, player);
    if (isBroken)
        return;
    auto work = [view] { updateGlasses(*view); };
    if (Crash crash; !runGuarded(work, crash)) {
        isBroken = true;
        failure("The mirrors went wrong ({}). They keep the picture of the 3D model until the next start.", crash.describe());
    }
}

} // namespace

void rememberMirrors(int car, std::string_view ini)
{
    std::vector<MirrorSetup> mirrors = mirrorsIn(ini, [car](const std::string& problem) { warning("BlurAddOns.ini of car {}: {}.", car, problem); });
    const std::lock_guard lock(g_wantedMutex);
    std::erase_if(g_wanted, [car](const Wanted& one) { return one.car == car; });
    for (MirrorSetup& mirror : mirrors)
        g_wanted.push_back({car, std::move(mirror)});
}

bool hookMirrors() { return watchDevice({&meetTexture, &findGlass, &letGoOfGlasses}) && hook(blur::address::kDrawMirror, &onDrawMirror, g_drawMirror); }

} // namespace addon
