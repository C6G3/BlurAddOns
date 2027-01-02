#pragma once
// Lights in the cabin of a car that one can switch, and what they shine on. Their lamps are parts of the car, which CarLights.cpp lights. See LightSetup.hpp
// for the settings.

#include "LightSetup.hpp"
#include "Math.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace addon {

/// Notes what the settings of a car say about the lights in its cabin. What is on now stays on. From any thread.
void rememberLights(int car, std::vector<LightSetup> setups);

/// How bright a lamp in the cabin is at this moment. `name`: what comes behind e_CabinLight_, only its letters count. `place`: where it is in the car.
/// From here on it is a light that one can switch, also when the settings don't know it. From any thread.
float cabinLamp(int car, std::string_view name, const Vec3& place);

/// The lights of a car that nobody sees without a lamp: they shine on nothing.
std::vector<std::string> lightsThatNeedLamp(int car);

enum class Switch { Ask = -1, Off = 0, On = 1, Other = 2 };

/// Switches a light of a car: 1 when it is on afterwards, 0 when it is off, -1 when the car has none of this name. From any thread.
int switchLight(int car, std::string_view name, Switch how);

/// Once per picture.
void updateLights();

/// Steps in where the game draws. False when that fails: then these lights shine on nothing.
bool hookLights();

} // namespace addon
