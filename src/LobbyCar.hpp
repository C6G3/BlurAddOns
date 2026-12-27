#pragma once
// The car that a player has when he comes into a lobby, or back into it after a race.

namespace addon {

/// Steps into the game where it chooses that car. Returns false when that fails.
bool hookLobbyCar();

} // namespace addon
