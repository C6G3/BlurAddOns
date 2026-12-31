#pragma once
// BlurAddOns.ini and the folders the plugin uses.

#include "Controls.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

namespace addon {

struct Settings {
    std::vector<std::filesystem::path> addOns; ///< "addons" next to Blur.exe, and next to the plugin
    std::filesystem::path cache;               ///< addons\_cache: 3D models and sounds of the cars of other players
    std::filesystem::path archive;             ///< cache\root.pak: the game's own 3D models

    bool anyEvent = true; ///< offer add-on cars also where an event doesn't allow their class

    bool send = true;    ///< let others in a LAN race see our cars
    bool receive = true; ///< see theirs
    bool lamps = true;   ///< and what everybody switches on: indicators, the light below a car, the siren
    std::uint32_t maxSize = 100u << 20; ///< bytes; bigger ones are neither sent nor taken
    std::uint16_t port = 20105;
    ControlKeys keys;
    std::array<std::uint8_t, 4> network{}; ///< all of this PC. Only the tests choose one
};

/// Reads the ini next to the plugin; whatever is missing keeps its default.
Settings loadSettings(const std::filesystem::path& pluginFile);

/// Writes the .ini file when there is none yet. It is inside the plugin and not beside it in its zip, because then an update would
/// take the player's own settings away.
void createSettings(const std::filesystem::path& pluginFile, std::string_view text);

} // namespace addon
