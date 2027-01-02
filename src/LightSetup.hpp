#pragma once
// The lights in the cabin of a car that one can switch. The lamp of one is a part of the 3D model with its name: e_CabinLight_Reading_Left is "Reading
// Left", and a lamp like any other of the car. Nothing has to be written for it. The group "cabin" of the lights says what is different from the usual:
//
//   "Reading Left": {
//       "brightness": 2,                twice as bright as other lamps
//       "on": true,                     it is on from the start
//       "fade": 0.3,                    so many seconds it takes to come on, and to go out
//
// A light can also shine on what is around it: on the seats, the console, the driver.
//
//       "cookie": {
//           "from": [0, 0.75, 0.27],    where it hangs, in metres from the middle of the car: to the right, up, forward. Without it: where its lamp is
//           "towards": [-0.35, 0, 0.1], what it is aimed at, in the same way
//           "angle": 75,                how wide its cone is, in degrees
//           "reach": 1.2,               how far it goes, in metres
//           "colour": "FFE0B0",
//           "intensity": 1              1 is a reading lamp
//       }
//   }
//
// (The plugin makes this light itself: that of the game never falls on a car.) Everything here is worked out from numbers; Lights.cpp puts it into the
// running game.

#include "Colour.hpp"
#include "Math.hpp"
#include "SettingsTree.hpp"
#include "ShaderPatch.hpp"

#include <optional>
#include <string>
#include <vector>

namespace addon {

struct LightSetup {
    std::string name; ///< Reading Left
    float brightness = 1;
    bool isOn = false;
    float fade = 0.2f;

    std::optional<Vec3> point; ///< nothing: where its lamp is
    Vec3 towards{0, -1, 0};
    float angle = 75, reach = 0; ///< with a reach of 0 it shines on nothing
    Colour colour{1, 0.88f, 0.7f};
    float strength = 1;

    friend bool operator==(const LightSetup&, const LightSetup&) = default;
};

/// All lights of the group "cabin". What makes no sense is told by the group.
std::vector<LightSetup> lightsIn(settings::Group cabin);

/// The same light, as it hangs in a car that stands there. `shown`: 0 is off, 1 is on.
LampNumbers lampIn(const Frame& car, const LightSetup& light, float shown);

} // namespace addon
