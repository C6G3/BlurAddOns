#pragma once
// How the driver shifts. The game has one movement for it: his right hand goes to the gear lever. With paddles behind the steering wheel his hands stay
// there, and one of them reaches in and pulls.

#include "game/Cars.hpp"

#include <array>
#include <optional>
#include <string_view>
#include <utility>

namespace addon {

enum class ShiftStyle {
    Stick,           ///< as in the game
    RightPaddle,     ///< one paddle on the right for both ways
    LeftPaddle,
    Paddles,         ///< right: one gear up, left: one down
    PaddlesReversed, ///< left: up, right: down
};
/// As the BlurAddOns.json of a car says it: "driver": { "shift": "paddles" }. When it says nothing, the 3D model does: with e_PaddleShift_Left and
/// e_PaddleShift_Right the driver pulls those, and without them he takes the gear lever.
inline constexpr std::array<std::pair<std::string_view, ShiftStyle>, 5> kShiftStyles{{{"stick", ShiftStyle::Stick},
                                                                                      {"right_paddle", ShiftStyle::RightPaddle},
                                                                                      {"left_paddle", ShiftStyle::LeftPaddle},
                                                                                      {"paddles", ShiftStyle::Paddles},
                                                                                      {"paddles_reversed", ShiftStyle::PaddlesReversed}}};

/// From any thread.
void rememberDriver(int car, std::optional<ShiftStyle> style);

/// How far the driver of this car pulls each paddle now: 0 to 1.
struct Pull {
    float left = 0, right = 0;
};
/// Once per picture, for every car: a new gear makes its driver pull.
Pull shiftOf(const blur::Vehicle& vehicle, float seconds);
/// There is no race any more.
void forgetDrivers();

/// Steps into the game where it moves the drivers. False when that fails: then all of them have a gear lever.
bool hookDriver();

} // namespace addon
