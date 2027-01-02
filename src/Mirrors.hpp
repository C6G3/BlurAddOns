#pragma once
// Brings the mirrors of add-on cars to life: each shows its part of what the game draws for the mirror in the middle of the screen.

#include "MirrorSetup.hpp"

#include <vector>

namespace addon {

/// Notes the mirrors of a car. From any thread.
void rememberMirrors(int car, std::vector<MirrorSetup> mirrors);

/// Steps into the game where it reads the pictures of 3D models, and where it draws its mirror. False when that fails: then the mirrors keep
/// the picture of the 3D model.
bool hookMirrors();

} // namespace addon
