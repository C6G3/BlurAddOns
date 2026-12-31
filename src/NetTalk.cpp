#include "NetTalk.hpp"

#include "game/Talk.hpp"

namespace addon {

bool isTalkPossible() { return blur::isLan() && blur::session() != nullptr; }

std::uint8_t numberInRace(std::size_t place) { return blur::numberInRace(place); }

void sendToOthers(std::uint8_t kind, std::span<const std::byte> content) { blur::sendToOthers(kind, content); }

std::span<const std::byte> contentOf(const blur::NetMessage& message) { return blur::contentOf(message); }

} // namespace addon
