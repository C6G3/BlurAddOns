#include "GameSiren.hpp"

#include "Bytes.hpp"
#include "Guard.hpp"
#include "SoundBank.hpp"
#include "Text.hpp"
#include "game/Files.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace addon {
namespace {

/// What they are called in the game, in the order of kGameSirens.
constexpr std::array<std::string_view, kGameSirens.size()> kInBank{"env_siren_02", "env_siren_01", "env_siren_03"};

std::optional<std::string_view> nameInBank(std::string_view name)
{
    const auto found = std::ranges::find_if(kGameSirens, [name](std::string_view one) { return compareNoCase(one, name) == 0; });
    return found != kGameSirens.end() ? std::optional(kInBank[static_cast<std::size_t>(found - kGameSirens.begin())]) : std::nullopt;
}

std::vector<char> wavOf(const BankSound& sound)
{
    constexpr std::uint16_t kPcm = 1, kChannels = 1, kBytes = sizeof(std::int16_t), kBits = 8 * kBytes;
    constexpr std::uint32_t kFormatSize = 16, kHeads = 4 + 8 + kFormatSize + 8;
    const auto size = static_cast<std::uint32_t>(sound.samples.size() * kBytes);
    const auto word = [](const char (&text)[5]) { return std::span(text).first(4); };
    ByteWriter file;
    file.putBytes(word("RIFF"));
    file.put(kHeads + size);
    file.putBytes(word("WAVE"));
    file.putBytes(word("fmt "));
    file.put(kFormatSize);
    file.put(kPcm);
    file.put(kChannels);
    file.put(sound.rate);
    file.put(sound.rate * kBytes);
    file.put(kBytes);
    file.put(kBits);
    file.putBytes(word("data"));
    file.put(size);
    file.putBytes({reinterpret_cast<const char*>(sound.samples.data()), size});
    return file.take();
}

} // namespace

bool isGameSiren(std::string_view name) { return nameInBank(name).has_value(); }

std::vector<char> sirenOf(std::span<const char> bank, std::string_view name)
{
    const std::optional<std::string_view> there = nameInBank(name);
    const std::optional<BankSound> sound = there ? soundIn(bank, *there) : std::nullopt;
    return sound && !sound->samples.empty() ? wavOf(*sound) : std::vector<char>();
}

std::vector<char> gameSiren(std::string_view name)
{
    std::optional<std::string> bank;
    auto read = [&bank] { bank = blur::contentOf("audio\\env_siren.baf"); };
    Crash crash;
    return runGuarded(read, crash) && bank ? sirenOf(*bank, name) : std::vector<char>();
}

} // namespace addon
