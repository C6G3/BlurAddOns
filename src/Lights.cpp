#include "Lights.hpp"

#include "Device.hpp"
#include "Guard.hpp"
#include "LightSetup.hpp"
#include "Log.hpp"
#include "OwnSettings.hpp"
#include "ShaderPatch.hpp"
#include "Text.hpp"
#include "game/Player.hpp"
#include "game/Textures.hpp"

#include <windows.h>

#include <d3d9.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <iterator>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace addon {
namespace {

using Microsoft::WRL::ComPtr;

/// A light of a car, and how it is now.
struct Light {
    int car;
    LightSetup setup;
    bool isOn;
    float shown; ///< 0 is off, 1 is on, and it takes a moment from one to the other

    /// How much of its light there is. Eyes find it even that way.
    float strength() const { return shown * shown; }
};
std::mutex g_mutex; ///< the game reads 3D models on a thread of its own, and a script may switch a light at any time
std::vector<Light> g_lights;

/// A lamp that one can see: its picture in the 3D model. Looked through thousands of times per picture, so nobody waits for these.
struct Lens {
    std::atomic<IDirect3DBaseTexture9*> lit = nullptr;   ///< the picture of the 3D model. Kept: so nothing else gets its address
    std::atomic<IDirect3DBaseTexture9*> unlit = nullptr; ///< what is drawn in its place while it is off: one colour, and nothing of it glows
    std::atomic<float> glow = 0;                         ///< 0: it is off
    int car = 0;                                         ///< with g_mutex, as all below
    std::string texture;
    Colour off{};
};
std::array<Lens, 16> g_lenses;

// What is below belongs to the thread that draws.

/// The lights that shine on something now, in the car the first player is in.
struct Shining {
    int car = 0;
    std::vector<Light> lights;
    bool isSent = false; ///< in this picture the graphics card knows them already, for a car and an eye that are there:
    Frame frame{};
    Vec3 eye{};
} g_shining;

/// A pixel shader of the game, and the same with lamps. Null when it draws something else.
struct Shaders {
    ComPtr<IDirect3DPixelShader9> own; ///< kept: so nothing else gets its address
    ComPtr<IDirect3DPixelShader9> lit;
};
std::array<std::unordered_map<IDirect3DPixelShader9*, Shaders>, kMostLamps> g_shaders; ///< with one lamp, with two, and so on: each costs some time
bool g_isBroken = false;

/// A 3D model has been read. When one of its pictures is that of a lamp, its place is noted.
void meetLens(const blur::Texture& texture)
{
    const std::string_view name = texture.name.get();
    const std::lock_guard lock(g_mutex);
    const auto light = std::ranges::find(g_lights, name, [](const Light& one) { return std::string_view(one.setup.texture); });
    if (name.empty() || light == g_lights.end())
        return;
    auto lens = std::ranges::find(g_lenses, name, [](const Lens& one) { return std::string_view(one.texture); });
    if (lens == g_lenses.end())
        lens = std::ranges::find_if(g_lenses, [](const Lens& one) { return one.texture.empty(); });
    if (lens == g_lenses.end()) {
        warning("There are more than {} lamps. \"{}\" always looks as in the 3D model.", g_lenses.size(), name);
        return;
    }
    lens->car = light->car;
    lens->texture = name;
    texture.picture->AddRef();
    if (IDirect3DBaseTexture9* const before = lens->lit.exchange(texture.picture))
        before->Release();
}

bool findLens(IDirect3DBaseTexture9* picture, Instead& instead)
{
    for (const Lens& lens : g_lenses) {
        if (lens.lit.load(std::memory_order_relaxed) != picture)
            continue;
        const float glow = lens.glow.load(std::memory_order_relaxed);
        IDirect3DBaseTexture9* const unlit = lens.unlit.load(std::memory_order_relaxed);
        instead = glow > 0 || unlit == nullptr ? Instead{picture, glow} : Instead{unlit, 1};
        return true;
    }
    return false;
}

/// A picture of one colour. Its fourth number says how much of it glows: nothing. So the light of the cabin falls on it, as on any other thing.
ComPtr<IDirect3DTexture9> plainPicture(IDirect3DDevice9& graphics, const Colour& colour)
{
    ComPtr<IDirect3DTexture9> made;
    D3DLOCKED_RECT memory{};
    if (FAILED(graphics.CreateTexture(1, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &made, nullptr)) || FAILED(made->LockRect(0, &memory, nullptr, 0)))
        return nullptr;
    const auto byte = [](float value) { return static_cast<BYTE>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255)); };
    *static_cast<D3DCOLOR*>(memory.pBits) = D3DCOLOR_ARGB(0, byte(colour[0]), byte(colour[1]), byte(colour[2]));
    made->UnlockRect(0);
    return made;
}

/// The copy with lamps, or null. The first time it has to be made.
IDirect3DPixelShader9* litShader(IDirect3DDevice9& graphics, IDirect3DPixelShader9& shader)
{
    const std::size_t count = std::min(g_shining.lights.size(), kMostLamps);
    const auto [known, isNew] = g_shaders[count - 1].try_emplace(&shader);
    if (!isNew)
        return known->second.lit.Get();
    known->second.own = &shader;
    UINT size = 0;
    if (FAILED(shader.GetFunction(nullptr, &size)) || size % sizeof(std::uint32_t) != 0)
        return nullptr;
    std::vector<std::uint32_t> words(size / sizeof(std::uint32_t));
    if (FAILED(shader.GetFunction(words.data(), &size)))
        return nullptr;
    const std::optional<std::vector<std::uint32_t>> changed = withLamps(words, count);
    if (!changed)
        return nullptr;
    if (const HRESULT result = graphics.CreatePixelShader(reinterpret_cast<const DWORD*>(changed->data()), &known->second.lit); FAILED(result))
        warning("The graphics card refuses a material with a lamp (0x{:08X}). Nothing shines on it.", static_cast<unsigned long>(result));
    return known->second.lit.Get();
}

/// Tells the graphics card where the lamps are now. A fast car is somewhere else in every picture. False: there is none of them here.
bool bringLamps(IDirect3DDevice9& graphics)
{
    const blur::Feed* const feed = blur::firstFeed();
    const blur::Vehicle* const vehicle = feed != nullptr ? blur::vehicleOf(*feed) : nullptr;
    if (vehicle == nullptr || vehicle->drawn == nullptr || vehicle->number != g_shining.car || feed->shown == nullptr)
        return false;
    const Frame& frame = vehicle->drawn->frame;
    const Vec3& eye = feed->shown->position;
    if (g_shining.isSent && frame == g_shining.frame && eye == g_shining.eye)
        return true;
    g_shining.isSent = true;
    g_shining.frame = frame;
    g_shining.eye = eye;
    LampRegisters now{};
    for (std::size_t i = 0; i < std::min(g_shining.lights.size(), std::size(now.lamps)); ++i)
        now.lamps[i] = lampIn(frame, g_shining.lights[i].setup, g_shining.lights[i].strength());
    now.eye[0] = eye.x;
    now.eye[1] = eye.y;
    now.eye[2] = eye.z;
    return SUCCEEDED(graphics.SetPixelShaderConstantF(LampRegisters::kFirst, &now.lamps[0].place[0], sizeof(now) / sizeof(float[4])));
}

IDirect3DPixelShader9* shade(IDirect3DDevice9& graphics, IDirect3DPixelShader9* shader)
{
    if (g_shining.lights.empty() || g_isBroken)
        return shader;
    IDirect3DPixelShader9* chosen = shader;
    auto work = [&] {
        if (IDirect3DPixelShader9* const lit = litShader(graphics, *shader); lit != nullptr && bringLamps(graphics))
            chosen = lit;
    };
    if (Crash crash; !runGuarded(work, crash)) {
        g_isBroken = true;
        failure("The lights in a cabin went wrong ({}). They shine on nothing until the next start.", crash.describe());
        return shader;
    }
    return chosen;
}

/// Every light on its way comes a bit further, and every lamp glows as much as its light is on.
void burn(IDirect3DDevice9& graphics, int car)
{
    static ULONGLONG last = GetTickCount64();
    const ULONGLONG now = GetTickCount64();
    const float seconds = static_cast<float>(now - last) / 1000;
    last = now;

    const std::lock_guard lock(g_mutex);
    g_shining.car = car;
    g_shining.lights.clear();
    g_shining.isSent = false;
    for (Light& light : g_lights) {
        const float step = light.setup.fade > 0 ? seconds / light.setup.fade : 1;
        light.shown = light.isOn ? std::min(light.shown + step, 1.0f) : std::max(light.shown - step, 0.0f);
        if (light.car == car && light.shown > 0 && light.setup.reach > 0 && g_shining.lights.size() < kMostLamps)
            g_shining.lights.push_back(light);
    }
    for (Lens& lens : g_lenses) {
        const auto light = std::ranges::find_if(g_lights, [&lens](const Light& one) { return one.car == lens.car && one.setup.texture == lens.texture; });
        if (lens.lit == nullptr || light == g_lights.end())
            continue;
        lens.glow = light->setup.brightness * light->strength();
        if (lens.unlit == nullptr || lens.off != light->setup.off) {
            lens.off = light->setup.off;
            if (IDirect3DBaseTexture9* const before = lens.unlit.exchange(plainPicture(graphics, lens.off).Detach()))
                before->Release();
        }
    }
}

} // namespace

void rememberLights(int car, std::string_view ini)
{
    std::vector<LightSetup> setups = lightsIn(ini, [car](const std::string& problem) { warning("BlurAddOns.ini of car {}: {}.", car, problem); });
    const std::lock_guard lock(g_mutex);
    std::vector<Light> lights;
    for (LightSetup& setup : setups) {
        const auto known = std::ranges::find_if(g_lights, [&](const Light& one) { return one.car == car && one.setup.name == setup.name; });
        const bool isOn = known != g_lights.end() ? known->isOn : setup.isOn;
        const float shown = known != g_lights.end() ? known->shown : isOn ? 1.0f : 0.0f;
        lights.push_back({car, std::move(setup), isOn, shown});
    }
    std::erase_if(g_lights, [car](const Light& one) { return one.car == car; });
    std::ranges::move(lights, std::back_inserter(g_lights));
}

int switchLight(int car, std::string_view name, Switch how)
{
    const std::lock_guard lock(g_mutex);
    const auto light = std::ranges::find_if(g_lights, [&](const Light& one) { return one.car == car && compareNoCase(one.setup.name, name) == 0; });
    if (light == g_lights.end())
        return -1;
    if (how != Switch::Ask)
        light->isOn = how == Switch::Other ? !light->isOn : how == Switch::On;
    return light->isOn ? 1 : 0;
}

void updateLights()
{
    {
        const std::lock_guard lock(g_mutex);
        if (g_lights.empty() || g_isBroken)
            return;
    }
    auto work = [] {
        IDirect3DDevice9* const graphics = gameDevice();
        if (graphics == nullptr || !stepIntoDevice(*graphics))
            return;
        const blur::Feed* const feed = blur::firstFeed();
        const blur::Vehicle* const vehicle = feed != nullptr ? blur::vehicleOf(*feed) : nullptr;
        burn(*graphics, vehicle != nullptr ? vehicle->number : 0);
        if (vehicle != nullptr)
            readChangedSettings(vehicle->number);
    };
    if (Crash crash; !runGuarded(work, crash)) {
        g_isBroken = true;
        failure("The lights in a cabin went wrong ({}). They stay as they are until the next start.", crash.describe());
    }
}

bool hookLights() { return watchDevice({&meetLens, &findLens, nullptr, &shade}); }

} // namespace addon
