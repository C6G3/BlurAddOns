#pragma once
// The keys with which the player switches the lamps, the horn and the siren of his car.

#include "Keys.hpp"

#include <array>
#include <cstddef>

namespace addon {

enum class Control : std::size_t { Left, Right, Hazard, Headlights, FogLights, Underglow, Horn, Siren, Count };
inline constexpr std::size_t kControls = static_cast<std::size_t>(Control::Count);

struct ControlKeys {
    std::array<KeyPress, kControls> keys{{{0xBC}, {0xBE}, {0xBF}, {'N'}, {'N', false, false, true}, {'N', true}, {'H'}, {'H', true}}}; ///< , . / N Alt+N Shift+N H Shift+H
};

/// Steps into the window of the game, where Windows tells it about the keys. False when that fails.
bool hookControls(const ControlKeys& keys);

/// What has been pressed since the last call. For the thread that works out the picture.
struct Pressed {
    std::array<bool, kControls> once{}; ///< by Control
    bool hornIsDown = false;
};
Pressed takePressed();

} // namespace addon
