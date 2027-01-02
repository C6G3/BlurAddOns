#include "Lights.hpp"

#include "Device.hpp"
#include "Guard.hpp"
#include "Log.hpp"
#include "OwnSettings.hpp"
#include "SettingsTree.hpp"
#include "ShaderPatch.hpp"
#include "game/Player.hpp"

#include <windows.h>

#include <d3d9.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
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
    float shown;              ///< 0 is off, 1 is on, and it takes a moment from one to the other
    std::optional<Vec3> lamp; ///< where its lamp is in the car, when the 3D model has one

    /// How much of its light there is. Eyes find it even that way.
    float strength() const { return shown * shown; }
};
std::mutex g_mutex; ///< a script may switch a light at any time
std::vector<Light> g_lights;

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

bool isCalled(const Light& light, int car, std::string_view name) { return light.car == car && settings::lettersOf(light.setup.name) == settings::lettersOf(name); }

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

/// Every light on its way comes a bit further.
void burn(int car)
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
        if (light.car != car || light.shown <= 0 || light.setup.reach <= 0 || g_shining.lights.size() == kMostLamps)
            continue;
        constexpr float kInFront = 0.01f; // metres from its lamp towards what it is aimed at: so it doesn't shine on what the lamp is in
        Light& shining = g_shining.lights.emplace_back(light);
        if (!light.setup.point && light.lamp)
            shining.setup.point = *light.lamp + normalized(light.setup.towards - *light.lamp, {0, -1, 0}) * kInFront;
    }
}

} // namespace

void rememberLights(int car, std::vector<LightSetup> setups)
{
    const std::lock_guard lock(g_mutex);
    std::vector<Light> lights;
    for (LightSetup& setup : setups) {
        const auto known = std::ranges::find_if(g_lights, [&](const Light& one) { return isCalled(one, car, setup.name); });
        if (known != g_lights.end()) {
            lights.push_back({car, std::move(setup), known->isOn, known->shown, known->lamp});
            g_lights.erase(known);
        } else {
            const bool isOn = setup.isOn;
            lights.push_back({car, std::move(setup), isOn, isOn ? 1.0f : 0.0f, std::nullopt});
        }
    }
    for (Light& light : g_lights) // a lamp of which they say nothing, or no longer
        if (light.car == car && light.lamp)
            lights.push_back({car, {.name = light.setup.name}, light.isOn, light.shown, light.lamp});
    std::erase_if(g_lights, [car](const Light& one) { return one.car == car; });
    std::ranges::move(lights, std::back_inserter(g_lights));
}

float cabinLamp(int car, std::string_view name, const Vec3& place)
{
    const std::lock_guard lock(g_mutex);
    auto light = std::ranges::find_if(g_lights, [&](const Light& one) { return isCalled(one, car, name); });
    if (light == g_lights.end())
        light = g_lights.insert(light, {car, {.name = std::string(name)}, false, 0, place});
    light->lamp = place;
    return light->setup.brightness * light->strength();
}

std::vector<std::string> lightsThatNeedLamp(int car)
{
    const std::lock_guard lock(g_mutex);
    std::vector<std::string> names;
    for (const Light& light : g_lights)
        if (light.car == car && light.setup.reach <= 0)
            names.push_back(light.setup.name);
    return names;
}

int switchLight(int car, std::string_view name, Switch how)
{
    const std::lock_guard lock(g_mutex);
    const auto light = std::ranges::find_if(g_lights, [&](const Light& one) { return isCalled(one, car, name); });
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
        burn(vehicle != nullptr ? vehicle->number : 0);
        if (vehicle != nullptr)
            readChangedSettings(vehicle->number);
    };
    if (Crash crash; !runGuarded(work, crash)) {
        g_isBroken = true;
        failure("The lights in a cabin went wrong ({}). They stay as they are until the next start.", crash.describe());
    }
}

bool hookLights() { return watchDevice({.shade = &shade}); }

} // namespace addon
