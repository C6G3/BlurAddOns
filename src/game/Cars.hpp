#pragma once
// The cars of a race, and their parts as they are drawn: only what the lamps of the cars need. The comments say where each thing is.

#include "Math.hpp"
#include "game/Addresses.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>

namespace blur {

/// How a lamp is drawn.
struct Lamp {
    static constexpr int kLamp = 5;

    void* const* functions; // 00  the second one hands these numbers to the shaders of the part
    std::byte unknown04[0xC];
    int kind;            // 10  kLamp: it is one
    std::byte unknown14[4];
    float colour[3];     // 18  its shaders don't use it
    float lit;           // 24  0: off, 1: on, 2: a tail lamp while braking
    float strength;      // 28  how bright it gets
};
static_assert(offsetof(Lamp, kind) == 0x10 && offsetof(Lamp, colour) == 0x18 && offsetof(Lamp, lit) == 0x24 && offsetof(Lamp, strength) == 0x28);

/// The game does this in every picture for the lamps that it knows.
inline void handToShaders(Lamp& lamp) { reinterpret_cast<void(__fastcall*)(Lamp*)>(lamp.functions[1])(&lamp); }

/// A part as the 3D model has it.
struct Element {
    addon::Frame seat;     // 00  where its zero point is in the car
    addon::Vec3 low, high; // 30  the box around it, seen from there
};
static_assert(offsetof(Element, low) == 0x30 && offsetof(Element, high) == 0x3C);

/// A part of a car that is being drawn.
struct Part {
    addon::Frame shown;     // 000  in the world
    addon::Frame seat;      // 030  in the car, or in the part it hangs on. From this the game works out `shown`
    std::byte unknown060[0x3C];
    const Part* parent;     // 09C  the part it hangs on, or null
    std::byte unknown0A0[0x1D];
    bool isGone;            // 0BD  a crash has torn it off
    std::byte unknown0BE[0x1E];
    Lamp* lamp;             // 0DC  or how something else is drawn: see Lamp::kind
    std::byte unknown0E0[0x14];
    const void* mesh;       // 0F4  null: an empty point
    const Element* element; // 0F8  null: the car hasn't got this part
    std::byte unknown0FC[0x58];
    int kind, place;        // 154  brake light, left
    std::byte unknown15C[0x28];
};
static_assert(sizeof(Part) == 0x184 && offsetof(Part, seat) == 0x30 && offsetof(Part, parent) == 0x9C && offsetof(Part, isGone) == 0xBD && offsetof(Part, lamp) == 0xDC && offsetof(Part, mesh) == 0xF4);
static_assert(offsetof(Part, element) == 0xF8 && offsetof(Part, kind) == 0x154);

/// The middle of a part, seen from its zero point, and in the world.
inline addon::Vec3 middleOf(const Part& part) { return part.mesh != nullptr ? (part.element->low + part.element->high) * 0.5f : addon::Vec3{}; }
inline addon::Vec3 middleInWorld(const Part& part) { return part.shown.toWorld(middleOf(part)); }
inline bool isLamp(const Part& part) { return part.lamp != nullptr && part.lamp->kind == Lamp::kLamp; }

inline constexpr int kPlaces = 16; ///< left, right, front... see PartNames.cpp
inline constexpr int kKinds = 37;  ///< door, bonnet, mirror...

struct PartsOfKind {
    Part places[kPlaces];
    std::byte unknown1840[4];
};
static_assert(sizeof(PartsOfKind) == 0x1844);

/// What is drawn of a car.
struct CarParts {
    std::byte unknown000[0x50];
    addon::Frame frame;        // 050
    std::byte unknown080[0x18];
    addon::Vec3 velocity;      // 098  metres per second, in the world
    std::byte unknown0A4[0x24];
    std::int8_t gear;          // 0C8  -1 is reverse
    std::byte unknown0C9[3];
    float revs;                // 0CC  per minute
    float revLimit;            // 0D0
    float throttle;            // 0D4  0 to 1
    float brake;               // 0D8
    float milesPerHour;        // 0DC
    float speed;               // 0E0  metres per second
    float steering;            // 0E4
    bool isHandbrakeOn;        // 0E8
    std::byte unknown0E9[3];
    bool hasLowBeam;           // 0EC
    std::byte unknown0ED[3];
    bool hasTailLights;        // 0F0
    std::byte unknown0F1;
    bool hasHighBeam;          // 0F2  only e_FogLight_... is lit with it
    bool isOnTheGround;        // 0F3  with all wheels
    std::byte unknown0F4[0xB4];
    PartsOfKind parts[kKinds]; // 1A8
};
static_assert(offsetof(CarParts, frame) == 0x50 && offsetof(CarParts, velocity) == 0x98 && offsetof(CarParts, gear) == 0xC8 && offsetof(CarParts, isOnTheGround) == 0xF3);
static_assert(offsetof(CarParts, parts) == 0x1A8);

/// The car behind a number that the game keeps for it, or null.
inline const Vehicle* vehicleBehind(std::uint32_t handle)
{
    return reinterpret_cast<const Vehicle*(__cdecl*)(const std::uint32_t*)>(address::kVehicleOf)(&handle);
}

inline CarParts* partsOf(const Vehicle& vehicle) { return reinterpret_cast<CarParts*>(const_cast<DrawnCar*>(vehicle.drawn)); }

/// The cars of a race.
struct RaceCars {
    struct Entry {
        std::uint32_t vehicle; ///< the number behind which it is
        std::byte unknown04[12];
    };
    struct Seat {
        std::int8_t car, controller;
    };

    std::byte unknown000[0x64];
    Entry cars[19];  // 064  there can be one more
    std::byte unknown194[0xC];
    int count;       // 1A0
    std::byte unknown1A4[0x148];
    Seat players[4]; // 2EC  which car each player on this PC has
    int playerCount; // 2F4
};
static_assert(offsetof(RaceCars, count) == 0x1A0 && offsetof(RaceCars, players) == 0x2EC && offsetof(RaceCars, playerCount) == 0x2F4);

/// Those of the race that is going on, in the same order on every PC. None when there is no race.
inline const RaceCars* raceCars()
{
    const std::byte* at = memoryAt<const std::byte*>(address::kGame);
    for (const std::uintptr_t offset : {address::kModeOffset, std::uintptr_t{0x30}, std::uintptr_t{0xA10}}) // the scene, the world in it, and the race there
        at = at != nullptr ? *reinterpret_cast<const std::byte* const*>(at + offset) : nullptr;
    return reinterpret_cast<const RaceCars*>(at);
}

inline std::span<const RaceCars::Entry> entriesOf(const RaceCars* race)
{
    const int count = race != nullptr ? std::clamp(race->count, 0, static_cast<int>(std::size(race->cars))) : 0;
    return count > 0 ? std::span<const RaceCars::Entry>(race->cars).first(static_cast<std::size_t>(count)) : std::span<const RaceCars::Entry>();
}

/// The place of the first player's own car in there, whichever one he sits in. -1: there is none.
inline int ownCarIn(const RaceCars* race)
{
    const int car = race != nullptr && race->playerCount > 0 ? race->players[0].car : -1;
    return car >= 0 && car < static_cast<int>(entriesOf(race).size()) ? car : -1;
}

/// How fast time goes for the cars: slower after a wreck.
inline float speedOfTime()
{
    const auto game = memoryAt<const std::uintptr_t>(address::kGame);
    const float speed = game != 0 ? *reinterpret_cast<const float*>(game + address::kSpeedInGame) : 1;
    return speed > 0 && speed <= 10 ? speed : 1;
}

} // namespace blur
