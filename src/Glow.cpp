#include "Glow.hpp"

#include "Device.hpp"
#include "Guard.hpp"
#include "Hook.hpp"
#include "Log.hpp"
#include "game/Addresses.hpp"

#include <windows.h>

#include <d3d9.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <mutex>
#include <utility>

namespace addon {
namespace {

using Microsoft::WRL::ComPtr;

#include "generated/GlowShaders.inc"

struct Corner {
    Vec3 place;
    std::array<float, 4> where;  ///< see shaders/glow.hlsl
    std::array<float, 4> colour;
};
static_assert(sizeof(Corner) == 44);

constexpr D3DVERTEXELEMENT9 kElements[] = {{0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
                                           {0, 12, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
                                           {0, 28, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
                                           D3DDECL_END()};

std::mutex g_mutex; ///< for g_glow
Glow g_glow;

// What is below belongs to the thread that draws.

struct Tools {
    IDirect3DDevice9* device = nullptr; ///< for which these were made
    ComPtr<IDirect3DVertexDeclaration9> corner;
    ComPtr<IDirect3DVertexShader9> place;
    ComPtr<IDirect3DPixelShader9> halo, pool;
} g_tools;
bool g_isBroken = false;

/// A halo of the game's that nobody sees: with it on the list, the game comes to where halos are drawn even when it has none of its own.
struct Nothing {
    std::byte unknown00[4]{};
    int drawnBy = 0;             ///< the number of what draws it
    Vec3 place;
    std::byte unknown14[0x4C]{};
} g_nothing;
static_assert(offsetof(Nothing, place) == 8);

void(__fastcall* g_collectHalos)(char*, void*, void*) = nullptr;
void(__fastcall* g_drawHalos)(void*, void*, void*, void*, void*, void*) = nullptr;

bool hasTools(IDirect3DDevice9& graphics)
{
    if (g_tools.device == &graphics)
        return g_tools.pool != nullptr;
    g_tools = {};
    g_tools.device = &graphics;
    const bool worked = SUCCEEDED(graphics.CreateVertexDeclaration(kElements, &g_tools.corner)) && SUCCEEDED(graphics.CreateVertexShader(kCornerShader, &g_tools.place))
                     && SUCCEEDED(graphics.CreatePixelShader(kHaloShader, &g_tools.halo)) && SUCCEEDED(graphics.CreatePixelShader(kPoolShader, &g_tools.pool));
    if (!worked) {
        g_tools.pool = nullptr;
        warning("The graphics card refuses the halos of lamps. Indicators, sirens and the light below a car have none.");
    }
    return worked;
}

/// From where this view is seen: the game has left it in the registers that its own halos need.
struct Eye {
    Vec3 place, right, up;
};
Eye eyeOf(IDirect3DDevice9& graphics)
{
    constexpr UINT kView = 8, kPlace = 24;
    float view[3][4]{}, place[4]{};
    graphics.GetVertexShaderConstantF(kView, view[0], 3);
    graphics.GetVertexShaderConstantF(kPlace, place, 1);
    return {{place[0], place[1], place[2]}, {view[0][0], view[1][0], view[2][0]}, {view[0][1], view[1][1], view[2][1]}};
}

void addSquare(std::vector<Corner>& corners, const Corner (&square)[4])
{
    for (const int corner : {0, 1, 2, 2, 1, 3})
        corners.push_back(square[corner]);
}

std::vector<Corner> cornersOf(const std::vector<Halo>& halos, const Eye& eye)
{
    constexpr float kInFront = 0.35f; // metres towards the eye: so the body of the car around a lamp doesn't cut its halo off
    constexpr float kFar = 25;        // from there on a halo keeps its size in the picture
    std::vector<Corner> corners;
    corners.reserve(halos.size() * 6);
    for (const Halo& halo : halos) {
        const Vec3 way = eye.place - halo.place;
        const float distance = length(way);
        const Vec3 towards = normalized(way, {0, 1, 0});
        const bool isToAllSides = halo.facing == Vec3{};
        const float seen = isToAllSides ? 1 : std::clamp(dot(halo.facing, towards) * 1.6f, 0.0f, 1.0f);
        if (seen <= 0 || halo.strength <= 0)
            continue;
        const float size = halo.size * std::max(distance / kFar, 1.0f);
        const Vec3 middle = halo.place + towards * std::min(kInFront, distance / 2);
        const std::array<float, 4> colour{halo.colour[0], halo.colour[1], halo.colour[2], halo.strength * seen};
        Corner square[4];
        for (int i = 0; i < 4; ++i) {
            const float x = i % 2 == 0 ? -1.0f : 1.0f, y = i < 2 ? 1.0f : -1.0f;
            square[i] = {middle + eye.right * (x * size) + eye.up * (y * size), {x, y, 0, 0}, colour};
        }
        addSquare(corners, square);
    }
    return corners;
}

std::vector<Corner> cornersOf(const std::vector<Pool>& pools, const Eye& eye)
{
    constexpr float kInFront = 0.25f; // metres towards the eye: it looks the same from there, and a road that isn't flat doesn't hide it
    std::vector<Corner> corners;
    corners.reserve(pools.size() * 6);
    for (const Pool& pool : pools) {
        const Vec3 along = normalized(pool.to - pool.from, {1, 0, 0}), across = normalized(cross(pool.up, along), {0, 0, 1});
        const Vec3 middle = (pool.from + pool.to) * 0.5f;
        const float half = length(pool.to - pool.from) / 2;
        const std::array<float, 4> colour{pool.colour[0], pool.colour[1], pool.colour[2], pool.strength};
        Corner square[4];
        for (int i = 0; i < 4; ++i) {
            constexpr float kEven = 0.25f; // of its length: the rest is for its ends
            const float x = i % 2 == 0 ? -1.0f : 1.0f, y = i < 2 ? 1.0f : -1.0f;
            const Vec3 place = middle + along * (x * half) + across * (y * pool.reach), way = eye.place - place;
            square[i] = {place + way * (kInFront / std::max(length(way), 1.0f)), {x, y, kEven, 0}, colour};
        }
        addSquare(corners, square);
    }
    return corners;
}

void draw(IDirect3DDevice9& graphics, const std::vector<Corner>& corners, IDirect3DPixelShader9* shader, D3DBLEND with)
{
    if (corners.empty())
        return;
    graphics.SetPixelShader(shader);
    graphics.SetRenderState(D3DRS_SRCBLEND, with);
    graphics.DrawPrimitiveUP(D3DPT_TRIANGLELIST, static_cast<UINT>(corners.size() / 3), corners.data(), sizeof(Corner));
}

void draw(IDirect3DDevice9& graphics, const Glow& glow)
{
    ComPtr<IDirect3DStateBlock9> before;
    if (!hasTools(graphics) || FAILED(graphics.CreateStateBlock(D3DSBT_ALL, &before)))
        return;
    const Eye eye = eyeOf(graphics);
    graphics.SetVertexDeclaration(g_tools.corner.Get());
    graphics.SetVertexShader(g_tools.place.Get());
    // (In the game, what is nearer has the bigger depth.)
    constexpr std::pair<D3DRENDERSTATETYPE, DWORD> kStates[] = {
        {D3DRS_ZENABLE, TRUE}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_ZFUNC, D3DCMP_GREATEREQUAL}, {D3DRS_ALPHATESTENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE},
        {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_SRGBWRITEENABLE, FALSE}, {D3DRS_COLORWRITEENABLE, 0x7},
        {D3DRS_ALPHABLENDENABLE, TRUE}, {D3DRS_SEPARATEALPHABLENDENABLE, FALSE}, {D3DRS_BLENDOP, D3DBLENDOP_ADD}, {D3DRS_DESTBLEND, D3DBLEND_ONE}};
    for (const auto& [name, value] : kStates)
        graphics.SetRenderState(name, value);

    // The light on the road brings out what is there, and in the dark there still is a little of it.
    std::vector<Corner> pools = cornersOf(glow.pools, eye);
    draw(graphics, pools, g_tools.pool.Get(), D3DBLEND_DESTCOLOR);
    draw(graphics, pools, g_tools.pool.Get(), D3DBLEND_DESTCOLOR);
    constexpr float kHaze = 0.2f;
    for (Corner& corner : pools)
        corner.colour[3] *= kHaze;
    draw(graphics, pools, g_tools.pool.Get(), D3DBLEND_ONE);
    draw(graphics, cornersOf(glow.halos, eye), g_tools.halo.Get(), D3DBLEND_ONE);
    before->Apply();
}

void __fastcall onCollectHalos(char* halos, void* unused, void* view)
{
    g_collectHalos(halos, unused, view);
    {
        const std::lock_guard lock(g_mutex);
        if (g_glow.halos.empty() && g_glow.pools.empty())
            return;
        g_nothing.place = g_glow.halos.empty() ? g_glow.pools.front().from : g_glow.halos.front().place;
    }
    g_nothing.drawnBy = *reinterpret_cast<const int*>(halos + blur::address::kNumberOfHalos);
    const int material = *reinterpret_cast<const int*>(halos + blur::address::kMaterialOfHalos);
    reinterpret_cast<void(__thiscall*)(void*, void*, int, int, int, int)>(blur::address::kDrawLater)(view, &g_nothing, material, 0, 0, 0);
}

void __fastcall onDrawHalos(void* halos, void* unused, void* view, void* one, void* things, void* range)
{
    g_drawHalos(halos, unused, view, one, things, range);
    IDirect3DDevice9* const graphics = gameDevice();
    if (g_isBroken || graphics == nullptr)
        return;
    Glow glow;
    {
        const std::lock_guard lock(g_mutex);
        glow = g_glow;
    }
    if (glow.halos.empty() && glow.pools.empty())
        return;
    auto work = [&] { draw(*graphics, glow); };
    if (Crash crash; !runGuarded(work, crash)) {
        g_isBroken = true;
        failure("The halos of the lamps went wrong ({}). There are none until the next start.", crash.describe());
    }
}

} // namespace

void showGlow(Glow glow)
{
    const std::lock_guard lock(g_mutex);
    g_glow = std::move(glow);
}

bool hookGlow()
{
    return hook(blur::address::kDrawHalos, &onDrawHalos, g_drawHalos) && hook(blur::address::kCollectHalos, &onCollectHalos, g_collectHalos);
}

} // namespace addon
