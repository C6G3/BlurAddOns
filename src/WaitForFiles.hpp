#pragma once
// While a race is loading, the game waits for the 3D models of other players' cars that are still on their way (ComingFiles.hpp).

#include "ComingFiles.hpp"

#include <filesystem>
#include <string>

namespace addon {

/// The files that the game waits for.
ComingFiles& comingFiles();

/// Steps in where the game opens files. `archive` is its cache\root.pak, and `folder` a place for what is taken out of there. Returns false when that fails.
bool hookFiles(const std::filesystem::path& archive, const std::filesystem::path& folder);

/// When a model out of this folder doesn't come, the race gets that of this car of the game instead: Ford_FocusRS_Stock.
void setStandIn(const std::filesystem::path& folder, const std::string& car);

} // namespace addon
