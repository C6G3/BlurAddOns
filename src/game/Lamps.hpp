#pragma once
// The lamps of a car in the game's memory: only what Lamps.cpp needs. The comments say where each thing is.

#include "game/Addresses.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace blur {

/// How a lamp is drawn.
struct Lamp {
    static constexpr int kLamp = 5;

    std::byte unknown00[0x10];
    int kind;            // 10  kLamp: it is one
    std::byte unknown14[0x10];
    float lit;           // 24  0: off, 1: on, 2: a tail lamp while braking
    float strength;      // 28  how bright it gets
};
static_assert(offsetof(Lamp, kind) == 0x10 && offsetof(Lamp, lit) == 0x24 && offsetof(Lamp, strength) == 0x28);

/// A part of a drawn car that is a lamp.
struct LampPart {
    std::byte unknown000[0xDC];
    Lamp* lamp;           // 0DC
    std::byte unknown0E0[0x74];
    int kind, place;      // 154  brake light, left
    std::byte unknown15C[0x28];
};
static_assert(sizeof(LampPart) == 0x184 && offsetof(LampPart, lamp) == 0xDC && offsetof(LampPart, kind) == 0x154);

/// What a crash has done to it.
struct DamagedLamp {
    std::byte unknown00[0xC];
    LampPart* part;       // 0C
    std::byte unknown10[0x16];
    bool isFlickering;    // 26
};
static_assert(offsetof(DamagedLamp, part) == 0xC && offsetof(DamagedLamp, isFlickering) == 0x26);

/// How far a lamp is on by what the car does now. All lamps of a kind go on and off together, and the car keeps what it told them last. Nothing
/// for lamps that nobody switches.
inline std::optional<float> howFarIsOn(const LampPart& part)
{
    constexpr int kPlaces = 16, kKinds = 37;
    constexpr std::size_t kPartsInCar = 0x1A8, kSizeOfKind = 0x1844;
    constexpr std::size_t kHasTailLights = 0xF0;
    struct Group {
        int kind;
        std::size_t told;
    };
    constexpr int kTailAndBrake = 33;
    constexpr Group kGroups[] = {{29, 0x3895C}, {26, 0x38960}, {27, 0x38964}, {30, 0x38968}, {28, 0x3896C}, {kTailAndBrake, 0x38970}}; // brake, head, tail, reverse, fog
    if (part.kind < 0 || part.kind >= kKinds || part.place < 0 || part.place >= kPlaces)
        return std::nullopt;
    const std::byte* car = reinterpret_cast<const std::byte*>(&part) - kPartsInCar - part.kind * kSizeOfKind - part.place * sizeof(LampPart);
    for (const auto& [kind, told] : kGroups) {
        if (kind != part.kind)
            continue;
        const bool isOn = *reinterpret_cast<const int*>(car + told) != 0;
        const bool isTailLight = kind == kTailAndBrake && *reinterpret_cast<const bool*>(car + kHasTailLights);
        return (isOn ? 1.0f : 0.0f) + (isTailLight ? 1.0f : 0.0f);
    }
    return std::nullopt;
}

} // namespace blur
