#pragma once
// The flares of the game's own: pictures at a lamp that always face the eye, such as the star at a headlight. What they look like is in the data of each car
// (the records VEH_LightFlares and Light_Object, in its "... flares.bin"). The comments say where each thing is.

#include "Math.hpp"
#include "game/Addresses.hpp"
#include "game/Cars.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

namespace blur {

/// One that exists, until somebody lets go of it. The game shows it by itself, and hides it behind what is in front.
struct Flare {
    static constexpr std::uint32_t kEverywhere = 0xFFFFFFFF, kWhite = 0xFFFFFFFF;

    std::byte unknown00[0x14];
    std::uint32_t views;  // 14  on whose part of a divided screen. 0: nowhere
    std::uint32_t id;     // 18  another one when the flare is somebody else's by now
    std::byte unknown1C[0x14];
    std::uint32_t colour; // 30  of all of it: 0xFFRRGGBB. The game leaves it white, so one sees the colours of the textures
    std::byte unknown34[0x1C];
    float brightness;     // 50
    std::byte unknown54[0x3C];
    float isOfPlayer;     // 90  1: of the car that the player sits in
};
static_assert(offsetof(Flare, views) == 0x14 && offsetof(Flare, id) == 0x18 && offsetof(Flare, colour) == 0x30 && offsetof(Flare, brightness) == 0x50 && offsetof(Flare, isOfPlayer) == 0x90);

struct FlareHandle {
    Flare* flare = nullptr;
    std::uint32_t id = 0;

    bool isThere() const { return flare != nullptr && flare->id == id; }
};

/// Where a flare is, and where its lamp looks. The game reads this for every picture, so it has to stay where it is in memory.
struct FlareSeat {
    std::uintptr_t functions = address::kFunctionsOfSeat;
    std::byte unknown04[0xC]{};
    addon::Vec3 place;                 // 10
    float unknown1C = 1;
    std::array<float, 4> turn{0, 0, 0, 1}; // 20  a quaternion: it turns "up" to where the lamp looks

    void lookTo(const addon::Vec3& way)
    {
        const float size = std::sqrt(way.x * way.x + way.z * way.z + (1 + way.y) * (1 + way.y));
        turn = size > 1e-3f ? std::array<float, 4>{way.z / size, 0, -way.x / size, (1 + way.y) / size} : std::array<float, 4>{1, 0, 0, 0};
    }
};
static_assert(offsetof(FlareSeat, place) == 0x10 && offsetof(FlareSeat, turn) == 0x20);

/// One that the game itself has made for a lamp of a car.
struct FlareOfLamp {
    std::byte unknown00[4];
    FlareHandle made; // 04
    std::byte unknown0C[0x44];
    const Part* lamp; // 50
    std::byte unknown54[0xC];
};
static_assert(sizeof(FlareOfLamp) == 0x60 && offsetof(FlareOfLamp, lamp) == 0x50);

inline std::span<const FlareOfLamp> flaresOfLamps(const CarParts& car)
{
    constexpr std::size_t kList = 0x38A64, kCount = 0x38A6C;
    const std::byte* const at = reinterpret_cast<const std::byte*>(&car);
    const auto* const list = *reinterpret_cast<const FlareOfLamp* const*>(at + kList);
    return {list, list != nullptr ? static_cast<std::size_t>(std::clamp(*reinterpret_cast<const int*>(at + kCount), 0, 256)) : 0};
}

/// What the game has for a flare to show: its textures, their sizes and how they fade. Null: the data of the car has none there. `line`: which one of the
/// record VEH_LightFlares.
inline const void* lookOfFlare(int car, int line)
{
    /// How one record of the data names another one.
    struct Reference {
        struct Table {
            std::uint16_t id;
            std::byte unknown02[6];
            const std::byte* records; // 08
        };
        const Table* table;
        std::uint16_t id, offset;

        const std::byte* record() const { return table != nullptr && table->id == id && table->records != nullptr ? table->records + offset : nullptr; }
    };
    static_assert(sizeof(Reference) == 8 && offsetof(typename Reference::Table, records) == 8);
    constexpr std::size_t kFlaresInCar = 0x6C, kLookInRecord = 4;
    const Car* const data = findCar(car);
    const std::byte* const lines = data != nullptr ? reinterpret_cast<const Reference*>(reinterpret_cast<const std::byte*>(data) + kFlaresInCar)->record() : nullptr;
    const std::byte* const record = lines != nullptr ? reinterpret_cast<const Reference*>(lines)[line].record() : nullptr;
    return record != nullptr ? *reinterpret_cast<const void* const*>(record + kLookInRecord) : nullptr;
}

/// What is in this place of a vehicle.
template <class T>
T ofVehicle(const Vehicle& vehicle, std::size_t place)
{
    return *reinterpret_cast<const T*>(reinterpret_cast<const std::byte*>(&vehicle) + place);
}
inline bool isOfPlayer(const Vehicle& vehicle) { return ofVehicle<bool>(vehicle, 0x2E6); }
inline bool isInView(const Vehicle& vehicle) { return ofVehicle<bool>(vehicle, 0x2F0); }
/// How bright its flares are at this time of day.
inline float brightnessOfFlares(const Vehicle& vehicle) { return ofVehicle<float>(vehicle, 0x8A0); }
/// Where all flares of a race are. There is room for 512.
inline void* flaresOfRace(const Vehicle& vehicle) { return ofVehicle<void*>(vehicle, 0x27C); }

/// Nothing is there when the game has no room for more. Nobody sees it until it has its `views`.
inline FlareHandle makeFlare(const Vehicle& vehicle, const void* look, const FlareSeat& seat)
{
    constexpr float kAsSeat[]{0, 0, 0, 1, 0, 0, 0}; // turned, and then moved, by nothing
    FlareHandle made;
    reinterpret_cast<FlareHandle*(__thiscall*)(void*, FlareHandle*, const void*, const float*, const FlareSeat*, const std::uint32_t*, float, float)>(address::kMakeFlare)(
        flaresOfRace(vehicle), &made, look, kAsSeat, &seat, &Flare::kWhite, 0, 0);
    if (made.isThere())
        made.flare->views = 0;
    return made;
}
inline void dropFlare(const Vehicle& vehicle, const FlareHandle& flare)
{
    if (flare.isThere())
        reinterpret_cast<void(__thiscall*)(void*, Flare*)>(address::kDropFlare)(flaresOfRace(vehicle), flare.flare);
}

} // namespace blur
