#pragma once
// A glow around lamps that the plugin draws itself into the world of the game ("flares" in the settings, "halos" in here): in any colour, and that can change
// with every picture. The game's own flares are pictures with a colour that is fixed. They are drawn when everything solid is there, in each view of the
// world, also in the mirrors.

#include "Colour.hpp"
#include "Math.hpp"

#include <vector>

namespace addon {

/// A lamp that one looks into.
struct Halo {
    Vec3 place;
    Vec3 facing;          ///< of length 1. From behind one doesn't see it. All 0: it shines to all sides
    Colour colour{};
    float size = 0.3f;    ///< metres from its middle to its border
    float strength = 1;
};

/// What there is from this picture on. From one thread; the pictures may be drawn on another.
void showHalos(std::vector<Halo> halos);

/// Steps into the drawing. False when that fails: then no lamp has a halo of ours.
bool hookGlow();

} // namespace addon
