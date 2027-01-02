#pragma once
// The plugin's own settings: BlurAddOns.json beside it, and the folders it uses.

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

    bool anyEvent = false; ///< offer add-on cars also where an event doesn't allow their class

    bool send = true;    ///< let others in a LAN race see our cars
    bool receive = true; ///< see theirs
    bool lamps = true;   ///< and what everybody switches on: indicators, the light below a car, the siren
    std::uint32_t maxSize = 100u << 20; ///< bytes; bigger ones are neither sent nor taken
    std::uint16_t port = 20105;
    ControlKeys keys;
    std::array<std::uint8_t, 4> network{}; ///< all of this PC. Only the tests choose one
};

/// Reads the file next to the plugin; whatever is missing keeps its default. When there is none yet, it gets `first` as its content.
Settings loadSettings(const std::filesystem::path& pluginFile, std::string_view first);

} // namespace addon
