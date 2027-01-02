#include "LampFlares.hpp"

#include "Guard.hpp"
#include "Hook.hpp"
#include "Log.hpp"
#include "game/Flares.hpp"
#include "game/Player.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <utility>

namespace addon {
namespace {

struct Wanted {
    int number = 0;
    std::vector<LampFlare> flares;
    std::vector<const blur::Part*> without;
};
std::map<const blur::CarParts*, Wanted> g_wanted;

/// Each lamp keeps its flare until the car goes: the game remembers in there how much of it was hidden in the last picture.
struct Made {
    const void* look = nullptr;
    blur::FlareSeat seat;
    blur::FlareHandle flare;
};
std::map<const blur::Vehicle*, std::map<const blur::Part*, Made>> g_made;
bool g_isBroken = false;

void(__fastcall* g_moveFlares)(const blur::Vehicle*, void*) = nullptr;

std::uint32_t inBytes(const Colour& colour)
{
    std::uint32_t bytes = 0xFF;
    for (const float part : colour)
        bytes = bytes << 8 | static_cast<std::uint32_t>(std::lround(std::clamp(part, 0.0f, 1.0f) * 255));
    return bytes;
}

void hide(const blur::FlareHandle& flare)
{
    if (flare.isThere())
        flare.flare->views = 0;
}

void move(const blur::Vehicle& vehicle)
{
    constexpr float kFarthest = 35, kFromBehind = -0.2f; // metres, and how far from behind one still sees a lamp: the same as for those of the game
    const blur::CarParts& parts = *blur::partsOf(vehicle);
    const auto wanted = g_wanted.find(&parts);
    if (const auto made = g_made.find(&vehicle); made != g_made.end())
        for (const auto& [lamp, one] : made->second)
            hide(one.flare);
    if (wanted == g_wanted.end())
        return;
    const auto& [number, flares, without] = wanted->second;
    for (const blur::FlareOfLamp& one : blur::flaresOfLamps(parts))
        if (std::ranges::find(without, one.lamp) != without.end())
            hide(one.made);
    const blur::Feed* const feed = flares.empty() || !blur::isInView(vehicle) ? nullptr : blur::firstFeed();
    if (feed == nullptr || feed->shown == nullptr)
        return;
    for (const LampFlare& flare : flares) {
        const Vec3 place = parts.frame.toWorld(flare.place), way = feed->shown->position - place, towards = normalized(way, {0, 1, 0});
        const Vec3 facing = flare.facing == Vec3{} ? towards : parts.frame.toWorld(flare.facing) - parts.frame.place;
        if (length(way) > kFarthest || dot(facing, towards) < kFromBehind)
            continue;
        Made& one = g_made[&vehicle][flare.lamp];
        const void* const look = blur::lookOfFlare(number, static_cast<int>(flare.look));
        if (look != one.look || !one.flare.isThere()) {
            blur::dropFlare(vehicle, one.flare);
            one.look = look;
            one.flare = look != nullptr ? blur::makeFlare(vehicle, look, one.seat) : blur::FlareHandle{};
        }
        if (!one.flare.isThere())
            continue;
        one.seat.place = place;
        one.seat.lookTo(facing);
        blur::Flare& shown = *one.flare.flare;
        shown.views = blur::Flare::kEverywhere;
        shown.colour = inBytes(flare.colour);
        shown.brightness = flare.brightness * blur::brightnessOfFlares(vehicle);
        shown.isOfPlayer = blur::isOfPlayer(vehicle) ? 1.0f : 0.0f;
    }
}

void __fastcall onMoveFlares(const blur::Vehicle* vehicle, void* unused)
{
    g_moveFlares(vehicle, unused);
    if (g_isBroken || vehicle == nullptr || vehicle->drawn == nullptr)
        return;
    auto work = [vehicle] { move(*vehicle); };
    if (Crash crash; !runGuarded(work, crash)) {
        g_isBroken = true;
        failure("The flares of the lamps went wrong ({}). Only the lamps of the game have one until the next start.", crash.describe());
    }
}

} // namespace

void showLampFlares(const blur::CarParts& car, int number, std::vector<LampFlare> flares, std::vector<const blur::Part*> without)
{
    g_wanted[&car] = {number, std::move(flares), std::move(without)};
}

void keepLampFlaresOf(const std::vector<const blur::CarParts*>& cars)
{
    std::erase_if(g_wanted, [&cars](const auto& one) { return std::ranges::find(cars, one.first) == cars.end(); });
}

void dropLampFlares(const blur::Vehicle& vehicle)
{
    const auto made = g_made.find(&vehicle);
    if (g_isBroken || made == g_made.end()) // (then their seats stay as well: the flares still point at them)
        return;
    for (const auto& [lamp, one] : made->second)
        blur::dropFlare(vehicle, one.flare);
    g_made.erase(made);
}

bool hookLampFlares() { return hook(blur::address::kMoveFlares, &onMoveFlares, g_moveFlares); }

} // namespace addon
