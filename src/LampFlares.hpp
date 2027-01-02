#pragma once
// Flares of the game's own (game/Flares.hpp) at lamps for which the game has none: those with a name or with a number that it doesn't know. They look as the
// data of the car says, and can have the colour of the lamp.

#include "CarLightSetup.hpp"
#include "Colour.hpp"
#include "Math.hpp"
#include "game/Cars.hpp"

#include <vector>

namespace blur {
struct Vehicle;
}

namespace addon {

/// A lamp that one looks into.
struct LampFlare {
    const blur::Part* lamp;
    GameFlare look;
    Vec3 place;             ///< in the car
    Vec3 facing;            ///< in the car, of length 1. All 0: to all sides
    float brightness = 1;   ///< 1: as the game has it for a lamp that is on
    Colour colour{1, 1, 1}; ///< of its light. White: one sees the colours of the textures
};

/// What a car has from this picture on. `without`: lamps where the flare that the game itself has made goes away. All of this is for the thread that moves the
/// cars.
void showLampFlares(const blur::CarParts& car, int number, std::vector<LampFlare> flares, std::vector<const blur::Part*> without);

/// Only these cars are there now.
void keepLampFlaresOf(const std::vector<const blur::CarParts*>& cars);

/// The car goes, and its flares with it.
void dropLampFlares(const blur::Vehicle& vehicle);

/// Steps in where the game moves its own ones. False when that fails: then lamps that the game doesn't know have none.
bool hookLampFlares();

} // namespace addon
