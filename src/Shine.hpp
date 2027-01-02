#pragma once
// What the lamps of a car do around themselves: a flare for whoever looks into one, and light on the road and on what stands there. Both follow what the lamp
// shows at this moment, unless the file of the car gives them a colour. And the light below a car.

#include "CarLightSetup.hpp"
#include "Glow.hpp"
#include "LampFlares.hpp"
#include "LampLook.hpp"
#include "RoadLights.hpp"
#include "game/Cars.hpp"

#include <array>
#include <optional>
#include <vector>

namespace addon {

/// A lamp that is lit in this picture.
struct ShiningLamp {
    const blur::Part* part;
    LampLook look;
    float lit = 1;      ///< how far it is on. 1 is as it looks when it is on
    Vec3 facing{};      ///< where it shines to, in the world. All 0: to all sides
    const CookieSetup* cookie = nullptr; ///< null: it throws no light. Lamps that have the same one and are at the same corner of the car throw one together
    const FlareSetup* flare = nullptr;   ///< null: the game draws one here itself, or nobody wants one
    std::optional<GameFlare> picture{};  ///< of the flare. Nothing: a soft glow
};

/// Everything that shines around the cars of a race in this picture.
struct ShineOfCar {
    std::vector<Halo> halos;
    std::vector<LampFlare> flares;
    std::vector<const blur::Part*> withoutFlare; ///< lamps where the one that the game draws itself goes away
    std::vector<Cookie> cookies;
    float below = 0; ///< how much light there is below the car, 0 to 1
};

/// `isNear`: one sees from the camera what the lamps throw on the road.
void addShine(const blur::CarParts& car, const std::vector<ShiningLamp>& lamps, bool isNear, ShineOfCar& all);

/// The light below a car. `colour` is that of its strips, as on a web page.
void addUnderglow(const blur::CarParts& car, const UnderglowSetup& setup, const Colour& colour, float intensity, ShineOfCar& all);

/// The colour a car is painted in, as bright as a lamp.
Colour paintOf(const blur::CarParts& car);

/// The high beam: a light in front of the car, besides that of the headlights. `lamps`: those that are it.
void addHighBeam(const blur::CarParts& car, const CookieSetup& setup, const std::vector<ShiningLamp>& lamps, ShineOfCar& all);
/// How the light of its headlights is, and `look` is that of the lamps themselves.
Headlights headlightsOf(const CookieSetup& setup, const LampLook& look);

} // namespace addon
