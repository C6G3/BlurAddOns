#pragma once
// What a lamp looks like while it is lit: the colour of its picture, and how bright that is. The flares and cookies of lamps follow this (Shine.hpp). When a
// page of BlurCef draws the lamp, this is what the page shows at this moment.

#include "Colour.hpp"
#include "game/Cars.hpp"

#include <optional>

namespace addon {

struct LampLook {
    Colour colour{1, 1, 1}; ///< of its light: the strongest part is 1. (Of a picture's colours this is the square)
    float brightness = 1;   ///< 0: black, 1: as bright as a lamp gets
    bool isLive = false;    ///< a page draws it, and in the next picture it can be another one

    friend bool operator==(const LampLook&, const LampLook&) = default;
};

/// Nothing when that can't be read. Only for the thread that draws: in this game that is the same as the one that moves the cars.
std::optional<LampLook> lookOf(const blur::Part& part);

/// The cars aren't there any more, and others may be in their place.
void forgetLooks();

} // namespace addon
