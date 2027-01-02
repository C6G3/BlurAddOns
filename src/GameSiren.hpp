#pragma once
// The sirens that the game has for its streets: audio\env_siren.baf, with three sounds that go on without a gap when they are played again and again. The plugin
// doesn't contain them; it takes them from the game when somebody switches his siren on.

#include <array>
#include <span>
#include <string_view>
#include <vector>

namespace addon {

/// What they are called in BlurAddOns.json, in the place of a file: a slow one, a fast one, and a very fast one.
inline constexpr std::array<std::string_view, 3> kGameSirens{"game siren 1", "game siren 2", "game siren 3"};

/// Upper and lower case are the same.
bool isGameSiren(std::string_view name);

/// One of them, as a .wav file. Empty when the game hasn't got it.
std::vector<char> gameSiren(std::string_view name);

/// The same out of the content of that file.
std::vector<char> sirenOf(std::span<const char> bank, std::string_view name);

} // namespace addon
