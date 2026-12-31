#pragma once
// What the BlurAddOns.ini of a car says about its indicators, the light below it, its horn and its siren. Nothing of it has to be there.
//
//   [Indicators]
//   Rear Left=BrakeLight Left       what blinks there when the 3D model has no e_SignalLight_BackLeft; several parts with a comma in between. Also
//                                   Rear Right, Front Left, Front Right, Left and Right (the mirrors)
//   PerMinute=90                    so often they blink
//   Step=0.055                      of several lamps in one place (e_SignalLight_FrontLeft_1, _2...) each one is lit so many seconds after the one before
//   Tick=indicator on.wav           what one hears when they go on, and
//   Tock=indicator off.wav          when they go off: a file as for the horn, or none
//   Volume=0.7
//   Dim=0.6                         how bright a brake light or a tail light gets that blinks. 1 is as bright as the lamp itself
//   Colour=FF9A00                   of the halo around an indicator
//   Halo=0.25                       how big that is, in metres. 0: none. Halo Front, Halo Rear and Halo Side (the mirrors) say it for some of them
//
//   [Underglow]                     with this section a car has it also when its 3D model has no points e_Underglow_Front, _Back, _Left and _Right
//   Colour=Paint                    the colour of the car, also without this line. Or a colour of its own: 00A8FF
//   Strength=1
//   Reach=0.9                       how far it goes on the road, in metres
//   Length=1                        how long its strips are. 2: twice as long as usual
//   On=0                            1: it is on from the start
//
//   [Headlights]
//   High Beam=FogLight Left, FogLight Right   the lamps of the high beam. The game has none: its e_FogLight_... are fog lights, and those named here aren't
//
//   [Switch]                        the lever with which the driver switches his lights
//   Sound=lever.wav                 a file as for the horn, or none
//   Volume=0.8
//
//   [Horn]
//   Sound=horn.wav                  a file in the folder "audio" of the add-on, or one of the plugin's own: horn.wav, police horn.wav
//   Police=police horn.wav          what the horn is while the siren is on
//   Volume=0.7                      1 is as loud as the file
//
//   [Siren]
//   Sound=wail.wav                  as above; of the plugin's own there are wail.wav, yelp.wav and two tones.wav. none: it is silent
//   Volume=0.5
//
//   [Siren Left]                    lamps that go on and off in a pattern. As many such sections as one likes, each with a name
//   Lamps=Siren 1, HeadLight Left   parts of the car
//   Pattern=11001100                1: they are lit, 0: they are dark, one after the other and then from the beginning
//   PerSecond=8                     so many of these steps
//   Brightness=1
//   Colour=FF0000                   of the halo around them. Without it they have none
//   Halo=0.6                        how big that is, in metres
//   While=siren                     the value in electrics.values that starts it, when it is on
//
//   [Rotate Beacon]                 a part that goes round
//   Part=Siren Dome
//   Speed=360                       degrees per second; or the name of a value in electrics.values
//   Axis=0 1 0                      the line around which it turns: its direction in the car, to the right, up, forward
//   Point=0 1.2 0.3                 and a point of it, in metres from the middle of the car. Without it, the middle of the part
//   While=siren

#include "Math.hpp"
#include "PartNames.hpp"

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace addon {

/// The places of indicators, as the game numbers them.
enum SignalPlace : int { kFrontLeft = 1, kFrontRight, kRearLeft, kRearRight, kSideLeft, kSideRight, kSignalPlaces };

/// Lamps that go on and off in a pattern.
struct Sequence {
    std::string name;
    std::vector<PartNumbers> lamps;
    std::vector<bool> pattern{true, false};
    float perSecond = 8;
    float brightness = 1;
    std::optional<std::array<float, 3>> colour;
    float halo = 0.6f;
    std::string when = "siren"; ///< the value that starts it

    friend bool operator==(const Sequence&, const Sequence&) = default;
};

struct Rotation {
    std::string name;
    PartNumbers part{};
    float speed = 360;
    std::string speedOf; ///< the value that says how fast. Empty: `speed`
    Vec3 axis{0, 1, 0};
    std::optional<Vec3> point;
    std::string when = "siren";

    friend bool operator==(const Rotation&, const Rotation&) = default;
};

/// A horn or a siren.
struct SoundSetup {
    std::string file;
    float volume = 1;

    friend bool operator==(const SoundSetup&, const SoundSetup&) = default;
};

struct CarLightSetup {
    std::array<std::vector<PartNumbers>, kSignalPlaces> instead; ///< by SignalPlace. Empty: the plugin looks for something itself
    float perMinute = 90;
    float step = 0;
    float dim = 0.6f;
    std::array<float, 3> haloColour{1, 0.5f, 0.03f};
    float haloFront = 0.25f, haloRear = 0.25f, haloSide = 0.25f;

    std::vector<PartNumbers> highBeams; ///< empty: the car has none

    bool hasUnderglow = false; ///< also without points for it in the 3D model
    std::optional<std::array<float, 3>> underglow; ///< nothing: the paint of the car
    float underglowStrength = 1;
    float underglowReach = 0.9f;
    float underglowLength = 1;
    bool isUnderglowOn = false;

    SoundSetup tick{"indicator on.wav", 0.7f}, tock{"indicator off.wav", 0.7f}, lever{"lever.wav", 0.8f};
    SoundSetup horn{"horn.wav", 0.7f}, policeHorn{"police horn.wav", 0.7f}, siren{"wail.wav", 0.5f};
    std::vector<Sequence> sequences;
    std::vector<Rotation> rotations;

    friend bool operator==(const CarLightSetup&, const CarLightSetup&) = default;
};

/// What is wrong in there goes to `complain`.
CarLightSetup carLightsIn(std::string_view ini, const std::function<void(const std::string&)>& complain);

} // namespace addon
