#pragma once
// The lights of the game that fall on something: one that throws a picture ("light cookie", as the headlights do), and one that shines to all sides. The
// comments say where each thing is.

#include "Math.hpp"
#include "game/Addresses.hpp"
#include "game/Cars.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace blur {

struct RoadLight {
    static constexpr std::uint16_t kPicture = 1, kPictures = 2; ///< 0 is a cone without one. The headlights have many: one for each distance, as a volume texture
    static constexpr std::int32_t kOnEverything = -1;

    std::byte unknown00[0xC];
    addon::Vec3 place;     // 0C
    float seenWithin;      // 18  metres
    float colour[3];       // 1C
    float unknown28;       // 28  the same for all lights of a car
    std::uint16_t kind;    // 2C
    std::byte unknown2E[2];
    std::uint32_t id;      // 30  another one when the light is somebody else's by now
    const void* picture;   // 34
    std::uint32_t views;   // 38  on whose part of a divided screen
    std::byte unknown3C[0x18];
    std::int32_t notOn;    // 54
};
static_assert(offsetof(RoadLight, colour) == 0x1C && offsetof(RoadLight, kind) == 0x2C && offsetof(RoadLight, id) == 0x30 && offsetof(RoadLight, notOn) == 0x54);

struct LightHandle {
    RoadLight* light = nullptr;
    std::uint32_t id = 0;

    bool isThere() const { return light != nullptr && light->id == id; }
};

/// The light of the headlights, in the game's data of a car. It reads them in every picture.
struct HeadlightNumbers {
    float colour[3];     // 00
    std::byte unknown0C[8];
    float width, reach;  // 14  metres
    float height;        // 1C
    float strength;      // 20
};
static_assert(offsetof(HeadlightNumbers, width) == 0x14 && offsetof(HeadlightNumbers, strength) == 0x20);
inline HeadlightNumbers& headlightNumbersOf(const CarParts& car)
{
    constexpr std::size_t kPlace = 0x38A00;
    return *reinterpret_cast<HeadlightNumbers*>(reinterpret_cast<std::uintptr_t>(&car) + kPlace);
}

/// The light that the game moves for them, or null.
inline RoadLight* headlightOf(const Vehicle& vehicle)
{
    constexpr std::size_t kPlace = 0x578;
    return *reinterpret_cast<RoadLight* const*>(reinterpret_cast<const std::byte*>(&vehicle) + kPlace);
}

/// A light with a colour of 1 that is as bright as the headlights: this times the two below.
inline constexpr float kHeadlightStrength = 0.75f * 10;
inline float brightnessOf(const Vehicle& vehicle)
{
    constexpr std::size_t kPlace = 0x898;
    return *reinterpret_cast<const float*>(reinterpret_cast<const std::byte*>(&vehicle) + kPlace);
}
/// The soft shadow below a car darkens everything that is there, and light as well. 1: as strong as usual. The game writes 1 and 0 itself, when a car appears or
/// vanishes, and leaves alone what is in between.
inline void setShadow(const Vehicle& vehicle, float strength)
{
    constexpr std::size_t kPlace = 0x890;
    float& shadow = *reinterpret_cast<float*>(reinterpret_cast<std::uintptr_t>(&vehicle) + kPlace);
    if (shadow > 0)
        shadow = strength;
}
/// How bright headlights are where the race is: 0.025 in full daylight, 0.5 at night.
inline float headlightsOfPlace()
{
    constexpr std::size_t kNumberInRules = 0x68, kHeadlightsInPlace = 0xAC;
    const std::byte* const rules = memoryAt<const std::byte*>(address::kRules);
    const std::byte* const place = rules == nullptr ? nullptr : reinterpret_cast<const std::byte*(__thiscall*)(std::uintptr_t, int)>(address::kFindCar)(
        address::kPlacesOfRaces, *reinterpret_cast<const int*>(rules + kNumberInRules));
    return place != nullptr ? *reinterpret_cast<const float*>(place + kHeadlightsInPlace) : 1;
}

/// What the lights of a car belong to.
inline void* sceneOf(const Vehicle& vehicle) { return reinterpret_cast<void*(__thiscall*)(const Vehicle*)>(address::kSceneOf)(&vehicle); }

/// Nothing is there when the game has no room for more.
inline LightHandle makeLight(void* scene, bool isRound)
{
    constexpr int kRooms = 9; // as for the headlights
    LightHandle made;
    reinterpret_cast<void(__cdecl*)(LightHandle*, void*, int)>(isRound ? address::kMakeRoundLight : address::kMakeThrowingLight)(&made, scene, 1);
    if (made.isThere())
        reinterpret_cast<void(__thiscall*)(RoadLight*, int)>(address::kGiveLightRooms)(made.light, kRooms);
    return made;
}
inline void dropLight(void* scene, const LightHandle& light, bool isRound)
{
    if (light.isThere())
        reinterpret_cast<void(__cdecl*)(void*, RoadLight*, std::uint32_t)>(isRound ? address::kDropRoundLight : address::kDropThrowingLight)(scene, light.light, light.id);
}

inline void placeRound(RoadLight& light, const addon::Vec3& place, float reach)
{
    reinterpret_cast<void(__thiscall*)(RoadLight*, const addon::Vec3*, float)>(address::kPlaceRoundLight)(&light, &place, reach);
}
/// `width` and `height` are those of the picture at the end of its reach.
inline void placeThrowing(RoadLight& light, const addon::Frame& seat, float reach, float width, float height)
{
    reinterpret_cast<void(__thiscall*)(RoadLight*, const addon::Frame*, float, float, float)>(address::kPlaceThrowingLight)(
        &light, &seat, reach, std::atan(width / reach / 2), std::atan(height / reach / 2));
}

} // namespace blur
