#pragma once
// What the BlurAddOns.ini in a car's own folder says: its mirrors and its lights.

#include <string_view>

namespace addon {

/// From any thread.
void rememberOwnSettings(int car, std::string_view ini);

/// Somebody may be moving a mirror while he looks into it: what he has changed in that file counts at once. Called for every picture, and looks
/// once a second.
void readChangedSettings(int car);

} // namespace addon
