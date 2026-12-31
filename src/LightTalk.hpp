#pragma once
// What the drivers of a race in the players' own network tell each other about the lamps, the horn and the siren of their cars. Every message says all of
// it, so it doesn't matter when one gets lost.

#include "CarLights.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <vector>

namespace addon {

/// How the lamps of a car are now.
struct LightNews {
    std::uint8_t car = 0;      ///< its number in the race, the same on every PC
    Switches switches;
    float blinking = 0;        ///< seconds since its indicators have begun
    float time = 0;            ///< seconds: where the patterns of its siren are
    std::uint32_t setup = 0;   ///< signatureOf() its patterns and rotations. The other PC may have none, or others
    bool hasUnderglow = false; ///< also without points for it in the 3D model
};

/// Two PCs with the same number know the same patterns and rotations.
std::uint32_t signatureOf(const CarLightSetup& setup);

std::vector<std::byte> written(const LightNews& news, std::uint16_t count);

class LightTalk {
public:
    static constexpr std::uint8_t kKind = 0xC8; ///< of these messages, among those of the game

    using Send = std::function<void(std::span<const std::byte> message)>;

    /// Once per picture: tells the others how the player's car is, when they don't know it yet.
    void tell(const LightNews& own, float seconds, const Send& send);
    /// A message of another player. Nothing: it is older than what one knows, or makes no sense.
    std::optional<LightNews> hear(std::uint8_t sender, std::span<const std::byte> message);
    /// The race is over.
    void forget();

private:
    std::optional<LightNews> m_told; ///< what the others know
    std::uint16_t m_count = 0;
    int m_times = 0;                 ///< that has been said so often
    float m_untilNext = 0;           ///< seconds
    std::map<std::uint8_t, std::uint16_t> m_heard; ///< the newest message of each player
};

} // namespace addon
