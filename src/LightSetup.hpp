#pragma once
// The lights in the cabin of a car that one can switch, as its BlurAddOns.ini says it:
//
//   [Light Arc]
//   Texture=chiron_light_arc        the picture of the 3D model on this lamp: how it looks while it is on
//   Brightness=3                    how bright it is then. 1 is as bright as the picture, more glows
//   Off=16181C                      how it looks while it is off, as a colour
//   On=1                            it is on from the start
//   Fade=0.3                        so many seconds it takes to come on, and to go out
//
// A light can also shine on what is around it: on the seats, the console, the driver.
//
//   Point=0 0.75 0.27               where it hangs, in metres from the middle of the car: to the right, up, forward
//   Towards=-0.35 0 0.1             what it is aimed at, in the same way
//   Angle=75                        how wide its cone is, in degrees
//   Reach=1.2                       how far it goes, in metres
//   Colour=FFE0B0
//   Strength=1                      1 is a reading lamp
//
// Everything here is worked out from numbers; Lights.cpp puts it into the running game.

#include "Math.hpp"
#include "ShaderPatch.hpp"

#include <array>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace addon {

using Colour = std::array<float, 3>; ///< red, green, blue, from 0 to 1

struct LightSetup {
    std::string name;    ///< Arc
    std::string texture; ///< empty: one only sees what it shines on
    float brightness = 2;
    Colour off{0.07f, 0.075f, 0.085f};
    bool isOn = false;
    float fade = 0.2f;

    Vec3 point, towards{0, -1, 0};
    float angle = 75, reach = 0; ///< with a reach of 0 it shines on nothing
    Colour colour{1, 0.88f, 0.7f};
    float strength = 1;

    friend bool operator==(const LightSetup&, const LightSetup&) = default;
};

/// All lights in the text of an .ini file. What is wrong in there goes to `complain`.
std::vector<LightSetup> lightsIn(std::string_view ini, const std::function<void(const std::string&)>& complain);

/// The same light, as it hangs in a car that stands there. `shown`: 0 is off, 1 is on.
LampNumbers lampIn(const Frame& car, const LightSetup& light, float shown);

} // namespace addon
