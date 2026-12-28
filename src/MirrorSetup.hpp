#pragma once
// What the mirrors of a car show, as its BlurAddOns.ini says it:
//
//   [Mirror Left]
//   Texture=chiron_mirror_left      the picture of the 3D model on this glass
//   Look=-13 1                      where one looks in it, in degrees from straight back: to the right and up
//   See=22 14                       how much one sees in it, in degrees: across and up and down
//   Brightness=1                    1 is as bright as the world
//
// The game draws only one picture of what is behind the car; every mirror gets its part of it. Everything here is worked out from numbers;
// Mirrors.cpp puts it into the running game.

#include <functional>
#include <string>
#include <string_view>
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

/// All mirrors in the text of an .ini file. What is wrong in there goes to `complain`, and that mirror is left out.
std::vector<MirrorSetup> mirrorsIn(std::string_view ini, const std::function<void(const std::string&)>& complain);

/// A part of a picture: 0 to 1 from its upper left corner.
struct Cutting {
    float left, top, right, bottom;
};

/// Which part of the picture behind the car a mirror shows. That picture is seen by a camera that looks back, so what is on the left of the car
/// is on its right. `across` and `upright`: where its edges are, one metre in front of the camera. Never more than there is: a mirror that would
/// look beyond the edge looks along it.
Cutting cuttingFor(const MirrorSetup& mirror, float across, float upright);

} // namespace addon
