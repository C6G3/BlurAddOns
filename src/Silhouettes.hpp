#pragma once
// The menus show a car as a silhouette, and those are in four files, one for each class. When a race begins, the game lets go of three of them
// and keeps the one with the class of the player's car: it allows no other class there. With an add-on car it can be another one. Who
// then wanted to try again with another car saw no silhouettes. So here all four stay.

#include <string_view>

namespace addon {

/// Whether this file has the silhouettes of one class: a name such as "car_icons_a", or a path to it.
bool hasSilhouettes(std::string_view file);

/// Steps into the game where it reads files with shapes and lets go of them. Returns false when that fails.
bool hookSilhouettes();

} // namespace addon
