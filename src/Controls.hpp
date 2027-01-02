#pragma once
// The keys with which the player switches the lamps, the horn and the siren of his car.

#include "Keys.hpp"

#include <array>
#include <cstddef>

namespace addon {

enum class Control : std::size_t { Left, Right, Hazard, Headlights, FogLights, Underglow, Horn, Siren, SirenSound, Flash, Count };
inline constexpr std::size_t kControls = static_cast<std::size_t>(Control::Count);

struct ControlKeys {
    /// , . / N Alt+N Shift+N H Shift+H Alt+H M
    std::array<KeyPress, kControls> keys{{{0xBC}, {0xBE}, {0xBF}, {'N'}, {'N', false, false, true}, {'N', true}, {'H'}, {'H', true}, {'H', false, false, true}, {'M'}}};
};

/// Steps into the window of the game, where Windows tells it about the keys. False when that fails.
bool hookControls(const ControlKeys& keys);

/// What has been pressed since the last call. For the thread that works out the picture.
struct Pressed {
    std::array<bool, kControls> once{};   ///< by Control
    std::array<bool, kControls> isDown{}; ///< at this moment
};
Pressed takePressed();

} // namespace addon
