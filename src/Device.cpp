#include "Device.hpp"

#include "Hook.hpp"
#include "Log.hpp"
#include "game/Addresses.hpp"
#include "game/Textures.hpp"

#include <windows.h>

#include <d3d9.h>

#include <array>
#include <atomic>
#include <cstddef>

namespace addon {
namespace {

// Places in the device's table of functions, and the register of g_vRenderColour in the shaders of the cars.
constexpr std::size_t kReset = 16, kSetTexture = 65, kSetPixelShader = 107;
constexpr UINT kRenderColour = 207;
/// What glows, the game shows this much brighter than its picture is.
constexpr float kGlow = 1.55f;

std::array<DeviceWatcher, 2> g_watchers;
std::atomic<std::size_t> g_count = 0;
std::atomic<bool> g_hasChangedGlow = false; ///< the last thing drawn was one of ours: the next one gets back what is usual

void(__cdecl* g_readTexture)(void*, blur::Texture*) = nullptr;
HRESULT(WINAPI* g_setTexture)(IDirect3DDevice9*, DWORD, IDirect3DBaseTexture9*) = nullptr;
HRESULT(WINAPI* g_setPixelShader)(IDirect3DDevice9*, IDirect3DPixelShader9*) = nullptr;
HRESULT(WINAPI* g_reset)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*) = nullptr;

void __cdecl onReadTexture(void* stream, blur::Texture* texture)
{
    g_readTexture(stream, texture);
    if (texture->picture != nullptr)
        for (std::size_t i = 0; i < g_count; ++i)
            if (g_watchers[i].onRead != nullptr)
                g_watchers[i].onRead(*texture);
}

void setGlow(IDirect3DDevice9& graphics, float brightness)
{
    const float colour[4] = {1, 1, 1, brightness};
    graphics.SetPixelShaderConstantF(kRenderColour, colour, 1);
}

HRESULT WINAPI onSetTexture(IDirect3DDevice9* graphics, DWORD stage, IDirect3DBaseTexture9* texture)
{
    Instead instead;
    if (texture != nullptr) {
        for (std::size_t i = 0; i < g_count; ++i) {
            if (g_watchers[i].find == nullptr || !g_watchers[i].find(texture, instead))
                continue;
            const HRESULT result = g_setTexture(graphics, stage, instead.picture);
            setGlow(*graphics, instead.brightness / kGlow);
            g_hasChangedGlow.store(true, std::memory_order_relaxed);
            return result;
        }
        if (g_hasChangedGlow.exchange(false, std::memory_order_relaxed))
            setGlow(*graphics, 1);
    }
    return g_setTexture(graphics, stage, texture);
}

HRESULT WINAPI onSetPixelShader(IDirect3DDevice9* graphics, IDirect3DPixelShader9* shader)
{
    if (shader != nullptr)
        for (std::size_t i = 0; i < g_count; ++i)
            if (g_watchers[i].shade != nullptr)
                shader = g_watchers[i].shade(*graphics, shader);
    return g_setPixelShader(graphics, shader);
}

HRESULT WINAPI onReset(IDirect3DDevice9* graphics, D3DPRESENT_PARAMETERS* how)
{
    for (DWORD stage = 0; stage < 16; ++stage)
        g_setTexture(graphics, stage, nullptr);
    for (std::size_t i = 0; i < g_count; ++i)
        if (g_watchers[i].letGo != nullptr)
            g_watchers[i].letGo();
    return g_reset(graphics, how);
}

} // namespace

IDirect3DDevice9* gameDevice()
{
    const auto display = blur::memoryAt<const std::uintptr_t>(blur::address::kDisplay);
    return display != 0 ? *reinterpret_cast<IDirect3DDevice9* const*>(display + blur::address::kDeviceInDisplay) : nullptr;
}

bool watchDevice(const DeviceWatcher& watcher)
{
    if (g_count == g_watchers.size() || (g_count == 0 && !hook(blur::address::kReadTexture, &onReadTexture, g_readTexture)))
        return false;
    g_watchers[g_count] = watcher;
    ++g_count;
    return true;
}

bool stepIntoDevice(IDirect3DDevice9& graphics)
{
    static const bool isIn = [&graphics] {
        void** const functions = *reinterpret_cast<void***>(&graphics);
        const bool worked = hook(reinterpret_cast<std::uintptr_t>(functions[kReset]), &onReset, g_reset)
                         && hook(reinterpret_cast<std::uintptr_t>(functions[kSetTexture]), &onSetTexture, g_setTexture)
                         && hook(reinterpret_cast<std::uintptr_t>(functions[kSetPixelShader]), &onSetPixelShader, g_setPixelShader);
        if (!worked)
            warning("The plugin can't step into the game's device. The mirrors of the cars keep the picture of the 3D model, and lamps in a cabin shine on nothing.");
        return worked;
    }();
    return isIn;
}

} // namespace addon
