#pragma once
// Lights in the cabin of an add-on car that one can switch: lamps that glow, and what they shine on. See LightSetup.hpp for the settings.

#include <string_view>

namespace addon {

/// Notes the lights that the BlurAddOns.ini of a car speaks of. What is on now stays on. From any thread.
void rememberLights(int car, std::string_view ini);

enum class Switch { Ask = -1, Off = 0, On = 1, Other = 2 };

/// Switches a light of a car: 1 when it is on afterwards, 0 when it is off, -1 when the car has none of this name. From any thread.
int switchLight(int car, std::string_view name, Switch how);

/// Once per picture.
void updateLights();

/// Steps into the game where it reads the pictures of 3D models. False when that fails: then lamps look as in the 3D model, and shine on nothing.
bool hookLights();

} // namespace addon
