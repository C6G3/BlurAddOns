#pragma once
// What the BlurAddOns.json of a car says about its lamps, its horn and its siren: the groups "lights", "horn" and "turning_parts". Nothing of it has to
// be there. docs/LIGHTS-AND-SIREN.md explains every name:
//
//   "lights": {
//       "lever": { "sound": "lever.wav", "volume": 0.8 },
//       "headlights": { "cookie": { "intensity": 1, "reach": 20 } },
//       "high_beam": { "flare": { "picture": "fogLight" }, "cookie": { "reach": 35 } },
//       "brake_lights": { "flare": false, "cookie": { "size": 1, "intensity": 1, "reach": 3, "colour": "auto", "picture": "round" } },
//       "indicators": { "per_minute": 90, "flare": { "size": 0.25, "intensity": 1, "colour": "auto" }, "mirrors": { "flare": false } },
//       "underglow": { "colour": "paint", "intensity": 1, "reach": 0.9, "length": 1, "picture": "strip", "on": false },
//       "siren": { "sounds": ["game siren 1"], "patterns": { "Left": { "lamps": ["Siren 1"], "pattern": "11001100", "per_second": 8 } } }
//   },
//   "horn": { "sound": "horn.wav", "with_siren": "police horn.wav", "volume": 0.7 },
//   "turning_parts": { "Beacon": { "part": "Siren Dome", "speed": 360, "axis": [0, 1, 0], "point": [0, 1.2, 0.3], "while": "siren" } }

#include "Colour.hpp"
#include "GameSiren.hpp"
#include "Math.hpp"
#include "PartNames.hpp"
#include "SettingsTree.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace addon {

/// The flares that the data of a car has for its lamps ("... flares.bin"), in the order of the game's record VEH_LightFlares.
enum class GameFlare : int { HeadLight, HeadLightInShowroom, RearLight, FogLight, BrakeLight, CentreBrakeLight, ReverseLight };

/// What one sees around a lamp when one looks into it. It always faces the eye.
struct FlareSetup {
    bool isOn = false;
    bool isWritten = false;           ///< by the one who made the car. Otherwise a lamp keeps the flare that the game itself gives it
    std::optional<GameFlare> picture; ///< one of the game. Nothing: a soft glow
    float size = 0.25f;               ///< of the glow: metres from its middle to its border
    float intensity = 1;              ///< times as bright as the lamp
    bool followsLamp = true;          ///< it has the colour of the lamp at this moment
    std::optional<Colour> colour;     ///< ... otherwise this one. Nothing: one sees the colours of its textures

    friend bool operator==(const FlareSetup&, const FlareSetup&) = default;
};

/// The light that a lamp throws on the road and on what stands there ("light cookie").
struct CookieSetup {
    bool isOn = false;
    float size = 1;               ///< times as wide as suits the lamp
    float intensity = 1;
    float reach = 3;              ///< metres
    std::optional<Colour> colour;
    std::string picture = "round"; ///< see RoadLights.hpp

    friend bool operator==(const CookieSetup&, const CookieSetup&) = default;
};

/// What a lamp does around itself.
struct Shine {
    FlareSetup flare;
    CookieSetup cookie;

    friend bool operator==(const Shine&, const Shine&) = default;
};

/// The lamps that are on with the beams of a car, or that the game switches by itself, as the groups in the file name them. e_HeadLight_... is on with both
/// beams, e_LowBeam_... and e_HighBeam_... with one of them.
enum class LampGroup : std::size_t { Headlights, LowBeam, HighBeam, FogLights, RunningLights, TailLights, BrakeLights, ReversingLights, Count };
inline constexpr std::size_t kLampGroups = static_cast<std::size_t>(LampGroup::Count);

/// The places of indicators, as the game numbers them.
enum SignalPlace : int { kFrontLeft = 1, kFrontRight, kRearLeft, kRearRight, kSideLeft, kSideRight, kSignalPlaces };

/// A file that is played, and how loud: 1 is as loud as the file.
struct SoundSetup {
    std::string file;
    float volume = 1;

    friend bool operator==(const SoundSetup&, const SoundSetup&) = default;
};

struct IndicatorSetup {
    enum Corner : std::size_t { kFront, kRear, kMirrors, kCorners };

    std::array<std::vector<PartNumbers>, kSignalPlaces> instead; ///< what blinks there, by SignalPlace. Empty: the plugin looks for something itself
    std::array<Shine, kCorners> shines = [] {
        const Shine usual{.flare = {.isOn = true}, .cookie = {.isOn = true}};
        return std::array<Shine, kCorners>{usual, usual, usual};
    }();
    float perMinute = 90;
    float step = 0;   ///< of several lamps in one place each one is lit so many seconds after the one before
    float dim = 0.6f; ///< how bright a brake light or a tail light gets that blinks
    SoundSetup on{"indicator on.wav", 0.25f}, off{"indicator off.wav", 0.25f};

    friend bool operator==(const IndicatorSetup&, const IndicatorSetup&) = default;
};

/// The light below a car.
struct UnderglowSetup {
    std::optional<bool> isThere;  ///< nothing: only when the 3D model has points for it
    bool isOn = false;            ///< from the start
    std::optional<Colour> colour; ///< nothing: the paint of the car
    float intensity = 1;
    float reach = 0.9f;           ///< metres on the road
    float length = 1;             ///< 2: its strips are twice as long as usual
    std::string picture = "strip";

    friend bool operator==(const UnderglowSetup&, const UnderglowSetup&) = default;
};

/// Lamps that go on and off in a pattern.
struct Sequence {
    std::string name;
    std::vector<PartNumbers> lamps;
    std::vector<bool> pattern{true, false};
    float perSecond = 8;        ///< steps
    float brightness = 1;
    std::string when = "siren"; ///< the value in electrics.values that starts it
    Shine shine{.flare = {.isOn = true, .size = 0.35f}, .cookie = {.isOn = true}};

    friend bool operator==(const Sequence&, const Sequence&) = default;
};

/// A part that goes round.
struct Rotation {
    std::string name;
    PartNumbers part{};
    float speed = 360;          ///< degrees per second
    std::string speedOf;        ///< the value that says how fast. Empty: `speed`
    Vec3 axis{0, 1, 0};
    std::optional<Vec3> point;  ///< nothing: the middle of the part
    std::string when = "siren";

    friend bool operator==(const Rotation&, const Rotation&) = default;
};

inline std::vector<SoundSetup> usualSirens()
{
    std::vector<SoundSetup> sirens;
    for (const std::string_view name : kGameSirens)
        sirens.push_back({std::string(name), 1});
    return sirens;
}

/// The light of the headlights is the game's own one, and this is how it is there: so nothing changes as long as the file says nothing else.
inline constexpr float kHeadlightReach = 20;
inline constexpr Colour kHeadlightColour{0.857f, 0.953f, 1};

struct CarLightSetup {
    static constexpr std::size_t kMostSirens = 4; ///< sounds

    std::array<Shine, kLampGroups> lamps = [] {
        std::array<Shine, kLampGroups> all{};
        const auto of = [&all](LampGroup group) -> Shine& { return all[static_cast<std::size_t>(group)]; };
        // The game puts these on the lamps that it knows, and the plugin puts them on the others: e_LowBeam_Left, e_BrakeLight_Left_2.
        constexpr std::pair<LampGroup, GameFlare> kUsual[] = {
            {LampGroup::Headlights, GameFlare::HeadLight}, {LampGroup::LowBeam, GameFlare::HeadLight},      {LampGroup::HighBeam, GameFlare::HeadLight},          {LampGroup::FogLights, GameFlare::FogLight},
            {LampGroup::TailLights, GameFlare::RearLight}, {LampGroup::BrakeLights, GameFlare::BrakeLight}, {LampGroup::ReversingLights, GameFlare::ReverseLight}};
        for (const auto& [group, flare] : kUsual)
            of(group).flare = {.isOn = true, .picture = flare, .followsLamp = false};
        of(LampGroup::Headlights).cookie = {.isOn = true, .reach = kHeadlightReach, .colour = kHeadlightColour, .picture = "game"};
        of(LampGroup::HighBeam).cookie = {.isOn = true, .reach = 2.5f * kHeadlightReach, .picture = "game"};
        return all;
    }();

    IndicatorSetup indicators;
    UnderglowSetup underglow;
    SoundSetup lever{"lever.wav", 0.8f};
    SoundSetup horn{"horn.wav", 0.7f};
    std::optional<std::string> hornWithSiren;       ///< another file for the horn while the lamps or the sound of the siren are on
    std::vector<SoundSetup> sirens = usualSirens(); ///< the key for it goes from one to the next, and then to none. Empty: the siren is silent
    std::vector<Sequence> sequences;
    std::vector<Rotation> rotations;

    const Shine& of(LampGroup group) const { return lamps[static_cast<std::size_t>(group)]; }

    friend bool operator==(const CarLightSetup&, const CarLightSetup&) = default;
};

/// Of the group "lights", and of the whole file for the two others. What makes no sense is told by the groups.
CarLightSetup carLightsIn(settings::Group& lights, settings::Group& file);

} // namespace addon
