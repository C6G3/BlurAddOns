#pragma once
// What the BlurAddOns.json in the folder of an add-on says: docs/ADD-ON-SETTINGS.md explains all of it.
//
//   {
//       "addon": { "id": "roadster", "share": true, "stand_in": "Koenigsegg_CCXR_Stock" },
//       "lights": { ... },          CarLightSetup.hpp, and the lamps in the cabin: LightSetup.hpp
//       "horn": { ... },            CarLightSetup.hpp
//       "turning_parts": { ... },   CarLightSetup.hpp
//       "mirrors": { ... },         MirrorSetup.hpp
//       "driver": { "shift": "paddles" },   Driver.hpp
//       "values": { "boost": 0.5 }  the first values in electrics.values
//   }

#include "CarLightSetup.hpp"
#include "Driver.hpp"
#include "LightSetup.hpp"
#include "MirrorSetup.hpp"
#include "SettingsTree.hpp"
#include "Value.hpp"

#include <optional>
#include <string>
#include <vector>

namespace addon {

inline constexpr const char* kSettingsFile = "BlurAddOns.json";

struct OwnSettings {
    std::string id;         ///< what the add-on is called in the tree of files, whatever its folder or file is called. Can be empty
    std::string standIn;    ///< the car of the game that others see who don't have it
    bool isShared = true;   ///< others in a LAN race see it and not the stand-in
    CarLightSetup lights;
    std::vector<LightSetup> cabin;
    std::vector<MirrorSetup> mirrors;
    std::optional<ShiftStyle> shift; ///< nothing: the 3D model says it
    Value::Table values;
};

/// `json`: the content of that file, nothing where there is none. `complain` hears about every mistake. When the file can't be read at all, there is nothing.
std::optional<OwnSettings> ownSettingsIn(const std::optional<std::string>& json, const settings::Complain& complain);

/// For all parts of the plugin that need to know. From any thread.
void rememberOwnSettings(int car, OwnSettings settings);

/// The same for the car of another player: only what one sees and hears of it from outside.
void rememberVisitorSettings(int car, OwnSettings settings);

/// Somebody may be moving a mirror while he looks into it: what he has changed in that file counts at once. Called for every picture, and looks
/// once a second.
void readChangedSettings(int car);

} // namespace addon
