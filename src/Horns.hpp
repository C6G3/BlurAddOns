#pragma once
// What the horns and sirens of all cars sound like from where the player is.

#include "Math.hpp"

#include <map>
#include <span>
#include <string>
#include <vector>

namespace addon {

/// The sounds that are a part of the plugin, "horn.wav" and so on.
using BuiltInSounds = std::map<std::string, std::span<const char>, std::less<>>;
void useBuiltInSounds(BuiltInSounds sounds);

/// A horn or a siren that is heard in this picture.
struct Sounding {
    const void* owner;  ///< tells it apart from all others
    int car;            ///< its number: its add-on can bring the file along
    std::string file;
    float volume;
    Vec3 place;         ///< in the world
    float comingCloser; ///< metres per second
};

/// Something in the cabin that is heard once: `owner` and `comingCloser` don't matter.
using Click = Sounding;

/// Once per picture of a race: all of them. `camera` is from where the player sees it.
void soundHorns(const std::vector<Sounding>& horns, const std::vector<Click>& clicks, const Frame& camera);

/// From time to time, also while there is no race, or a menu is open: then they fall silent.
void quietHorns();

/// The files of a car may have changed.
void forgetSoundsOf(int car);

} // namespace addon
