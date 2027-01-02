#pragma once
// Takes a sound out of a bank of the game (.baf).

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace addon {

struct BankSound {
    std::uint32_t rate = 0;            ///< samples per second
    std::vector<std::int16_t> samples; ///< of its first channel
};

/// The sound with this name. Upper and lower case are the same. Nothing when there is none, or when the bank is damaged.
std::optional<BankSound> soundIn(std::span<const char> bank, std::string_view name);

} // namespace addon
