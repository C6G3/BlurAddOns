#pragma once
// The showroom of the menus lets the engine of a car rev when the player has chosen it. The game has 42 recordings for that; a car that brings
// one of its own, as audio\showroom.wav, is heard with that.

#include "game/Lua.hpp"

namespace addon {

/// Steps into the game where it begins to load the car for the showroom, and where the menus play their sounds.
bool hookShowroom();

/// Once per frame of the menus.
void updateShowroom(lua::State* L);

} // namespace addon
