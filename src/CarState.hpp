#pragma once
// How the player's car is, beyond the numbers that the game keeps for its dials: how much of it is left, and what its wheels do on the road.

#include "Math.hpp"
#include "game/Cars.hpp"

namespace addon {

/// Cars in Blur have no driving aids. But one sees when a real car would step in: these are true only at that moment.
struct Aids {
    bool isSpinning = false; ///< traction control: the wheels turn faster than the car drives
    bool isSliding = false;  ///< stability control: the car goes somewhere else than it looks
    bool isLocking = false;  ///< anti-lock brakes: the wheels turn slower than the car drives
};

/// Once per picture, for the player's car. `seconds`: since the picture before.
Aids aidsOf(const blur::Vehicle& vehicle, float seconds);

/// 1: nothing has happened to the player's car, 0: it is a wreck.
float healthOfOwnCar();

/// There is no race any more.
void forgetHealth();

/// Steps into the game where it tells the screen about the player. False when that fails.
bool hookCarState();

} // namespace addon
