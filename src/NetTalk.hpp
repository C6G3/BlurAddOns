#pragma once
// Tells the other PCs of a race in the players' own network something, through the game's own connection between them.

#include <cstddef>
#include <cstdint>
#include <span>

namespace blur {
struct NetMessage;
}

namespace addon {

/// The players of this race have met in their own network.
bool isTalkPossible();

/// The number of a car of the race, by its place in blur::RaceCars: the same on every PC. 0: there is none.
std::uint8_t numberInRace(std::size_t place);

/// To everybody else in this race. It may get lost.
void sendToOthers(std::uint8_t kind, std::span<const std::byte> content);

/// What a message says that has come from another PC.
std::span<const std::byte> contentOf(const blur::NetMessage& message);

} // namespace addon
