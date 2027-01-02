#pragma once
// What another PC gets of an add-on in a LAN race: only what it takes to see, feel and hear the car there. And the other
// way round: whether what has come from another PC is that, and nothing else. It comes from people one may not know, and
// the game reads it with code that trusts every file.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace addon {

class PieceReader;

/// Whether it takes a file of this name: the car's data, its 3D models, its sounds, the clips that move its parts, and what its BlurAddOns.json says about
/// its lamps. That is one of a few folders, one of a few endings and a plain name. No pictures, no texts, no scripts, and nothing that Windows could start.
bool isCarFile(const std::string& file);

/// ... but the car is also there without it: its settings, a clip, or the sound of a door.
bool isExtra(const std::string& file);

/// ... and it comes after the rest: the 3D models, because they are big, and sounds that others hardly ever hear: that of a door, and the engine as whoever
/// drives the car hears it ("roadster.baf", when there is a "roadster_ai.baf" for the others). `all`: the files of the add-on.
bool isLate(const std::string& file, const std::vector<std::string>& all);
/// Whether a file of this kind may do so.
bool canBeLate(const std::string& file);

/// Throws std::runtime_error when the content isn't what the name says, or when it is more than a part of a car.
void checkCarFile(const std::string& file, std::span<const char> content);
/// The same for one that comes late. For that its first bytes are enough, and its size.
void checkLateFile(const std::string& file, PieceReader& content);
inline constexpr std::size_t kFirstBytes = 64;

} // namespace addon
