#pragma once
// What the mirrors of a car show, as the group "mirrors" in its BlurAddOns.json says it:
//
//   "Left": {
//       "texture": "roadster_mirror_left",  the picture of the 3D model on this glass
//       "look": [-13, 1],                 where one looks in it, in degrees from straight back: to the right and up
//       "see": [22, 14],                  how much one sees in it, in degrees: across and up and down
//       "brightness": 1                   1 is as bright as the world
//   }
//
// The game draws only one picture of what is behind the car; every mirror gets its part of it. Everything here is worked out from numbers;
// Mirrors.cpp puts it into the running game.

#include "SettingsTree.hpp"

#include <string>
#include <vector>

namespace addon {

struct MirrorSetup {
    std::string name;    ///< Left
    std::string texture;
    float right = 0, up = 0;
    float wide = 20, high = 12;
    float brightness = 1;

    friend bool operator==(const MirrorSetup&, const MirrorSetup&) = default;
};

/// All mirrors of that group. What makes no sense is told by the group, and a mirror without a texture is left out.
std::vector<MirrorSetup> mirrorsIn(settings::Group all);

/// A part of a picture: 0 to 1 from its upper left corner.
struct Cutting {
    float left, top, right, bottom;
};

/// Which part of the picture behind the car a mirror shows. That picture is seen by a camera that looks back, so what is on the left of the car
/// is on its right. `across` and `upright`: where its edges are, one metre in front of the camera. Never more than there is: a mirror that would
/// look beyond the edge looks along it.
Cutting cuttingFor(const MirrorSetup& mirror, float across, float upright);

} // namespace addon
