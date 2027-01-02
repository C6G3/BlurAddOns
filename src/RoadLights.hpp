#pragma once
// Light on the road and on what stands there ("light cookies"), made with the game's own lights: they throw a picture, as a slide projector does. They go
// through cars and never shine on one. A car of the game has one of these, for its headlights.
//
// The pictures are
//   round     bright in its middle, and dark at its border
//   strip     a line with soft ends, and light that fades out around it
//   game      that of the headlights
//   any other name: a file in the folder "cookies" of the add-on (.png, .dds, .jpg, .tga or .bmp)

#include "Colour.hpp"
#include "Math.hpp"

#include <string>
#include <vector>

namespace blur {
struct CarParts;
}

namespace addon {

struct Cookie {
    Frame seat;                 ///< where it hangs in the car. Its forward is where it shines to, and its right is that of the picture
    float reach = 3;            ///< metres
    float width = 3, height = 3; ///< metres, at the end of its reach
    bool isRound = false;       ///< it throws no picture, and shines to all sides
    Colour light{};             ///< 1: as bright as the headlights
    std::string picture = "round";
    bool isSteady = false;      ///< it is equally bright everywhere. Headlights aren't: in daylight the game makes them faint, and at night strong

    friend bool operator==(const Cookie&, const Cookie&) = default;
};

/// What a car throws from this picture on, besides its headlights. `number`: which car it is, for the files of its add-on. Empty: nothing any more.
/// `below`: how much of it falls below the car, 0 to 1. The car's own shadow would lie over that light, so it fades.
void throwCookies(const blur::CarParts& car, int number, std::vector<Cookie> cookies, float below = 0);

/// The one light of its headlights: how it is instead of as in the game.
struct Headlights {
    Colour colour{};
    float width = 0, height = 0, reach = 0; ///< metres
    float strength = 0;
    std::string picture;

    friend bool operator==(const Headlights&, const Headlights&) = default;
};
Headlights usualHeadlights();
/// The game keeps these numbers, so this is needed once per change.
void changeHeadlights(const blur::CarParts& car, int number, const Headlights& wanted);

/// Only these cars are there now.
void keepCookiesOf(const std::vector<const blur::CarParts*>& cars);

/// Somebody may have changed a picture of the car. From any thread; all others belong to the one that moves the cars.
void forgetCookiePictures(int number);

/// Steps in where the game moves the light of the headlights. False when that fails: then lamps only glow.
bool hookRoadLights();

} // namespace addon
