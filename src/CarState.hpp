#pragma once
// How the player's car is, beyond the numbers that the game keeps for its dials: how much of it is left, whether its engine smokes, and what the game's own
// driving aids do.

#include "game/Cars.hpp"

namespace addon {

/// Each is true only while it does something.
struct Aids {
    bool isSpinning = false; ///< traction control: the game takes power away, because a wheel spins
    bool isLocking = false;  ///< anti-lock brakes: it lets go of a brake, because a wheel stands still
    bool isSliding = false;  ///< stability control. The game has none: here it is when one would step in, because the car goes somewhere else than it looks
};

/// Once per picture, for the player's car. `seconds`: since the picture before.
Aids aidsOf(const blur::Vehicle& vehicle, float seconds);

/// 1: nothing has happened to it, 0: it is a wreck. Once per picture.
float healthOf(const blur::Vehicle& vehicle);

/// What the game lets out of the engine: 0 nothing, 1 thin smoke, 2 thick smoke.
int smokeOf(const blur::Vehicle& vehicle);

/// There is no race any more.
void forgetHealth();

} // namespace addon
