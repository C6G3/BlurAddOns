#pragma once
// Light that the plugin draws itself into the world of the game: halos around lamps, and pools of light on the road below a car. In any colour,
// which the game's own ones can't have. They are drawn when everything solid is there, in each view of the world, also in the mirrors.

#include "Math.hpp"

#include <array>
#include <vector>

namespace addon {

/// A lamp that one looks into.
struct Halo {
    Vec3 place;
    Vec3 facing;                ///< of length 1. From behind one doesn't see it. All 0: it shines to all sides
    std::array<float, 3> colour{};
    float size = 0.3f;          ///< metres from its middle to its border
    float strength = 1;
};

/// Light on the road: a long one with round ends.
struct Pool {
    Vec3 from, to;              ///< its ends, on the road: there it is dark
    Vec3 up{0, 1, 0};           ///< away from the road, of length 1
    std::array<float, 3> colour{};
    float reach = 1;            ///< metres, to both sides of the line between them
    float strength = 1;
};

struct Glow {
    std::vector<Halo> halos;
    std::vector<Pool> pools;
};

/// What there is from this picture on. From one thread; the pictures may be drawn on another.
void showGlow(Glow glow);

/// Steps into the drawing. False when that fails: then no lamp has a halo of ours.
bool hookGlow();

} // namespace addon
