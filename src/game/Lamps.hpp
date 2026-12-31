#pragma once
// What the game does with the lamps of a car: only what the plugin needs. The comments say where each thing is.

#include "game/Cars.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace blur {

/// What a crash has done to it.
struct DamagedLamp {
    std::byte unknown00[0xC];
    Part* part;           // 0C
    std::byte unknown10[0x16];
    bool isFlickering;    // 26
};
static_assert(offsetof(DamagedLamp, part) == 0xC && offsetof(DamagedLamp, isFlickering) == 0x26);

/// How far the lamps of a kind are on by what the car does now. All lamps of a kind go on and off together, and the car keeps what it told them last. Nothing
/// for lamps that nobody switches.
inline std::optional<float> howFarIsOn(const CarParts& parts, int wanted)
{
    constexpr std::size_t kHasTailLights = 0xF0;
    struct Group {
        int kind;
        std::size_t told;
    };
    constexpr int kTailAndBrake = 33;
    constexpr Group kGroups[] = {{29, 0x3895C}, {26, 0x38960}, {27, 0x38964}, {30, 0x38968}, {28, 0x3896C}, {kTailAndBrake, 0x38970}}; // brake, head, tail, reverse, fog
    const std::byte* const car = reinterpret_cast<const std::byte*>(&parts);
    for (const auto& [kind, told] : kGroups) {
        if (kind != wanted)
            continue;
        const bool isOn = *reinterpret_cast<const int*>(car + told) != 0;
        const bool isTailLight = kind == kTailAndBrake && *reinterpret_cast<const bool*>(car + kHasTailLights);
        return (isOn ? 1.0f : 0.0f) + (isTailLight ? 1.0f : 0.0f);
    }
    return std::nullopt;
}

/// The same for a lamp in its place in a car.
inline std::optional<float> howFarIsOn(const Part& part)
{
    if (part.kind < 0 || part.kind >= kKinds || part.place < 0 || part.place >= kPlaces)
        return std::nullopt;
    const std::byte* car = reinterpret_cast<const std::byte*>(&part) - offsetof(CarParts, parts) - part.kind * sizeof(PartsOfKind) - part.place * sizeof(Part);
    return howFarIsOn(*reinterpret_cast<const CarParts*>(car), part.kind);
}

} // namespace blur
