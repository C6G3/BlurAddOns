// A bank is "BANK", how long its head is, a version and how many sounds there are. After the head comes a record for each of them: "WAVE", how long the record is,
// the kind of sound, a name of up to 32 letters, where its samples are in the file, how many bytes they are, and then, by its kind, what one has to know to play it.

#include "SoundBank.hpp"

#include "Text.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <utility>

namespace addon {
namespace {

constexpr std::size_t kHead = 0x34, kRecord = 76, kPlainRecord = 80, kName = 32;
enum Kind : std::uint32_t { kPlain = 3, kPacked = 7 };

std::uint32_t numberAt(std::span<const char> data, std::size_t at)
{
    std::uint32_t number = 0;
    std::memcpy(&number, data.data() + at, sizeof(number));
    return number;
}

bool says(std::span<const char> data, std::size_t at, std::string_view word) { return std::string_view(data.data() + at, word.size()) == word; }

/// 16 bits for each sample; the channels take turns.
std::vector<std::int16_t> plainSamples(std::span<const char> data, std::size_t channels)
{
    std::vector<std::int16_t> samples(data.size() / (2 * channels));
    for (std::size_t i = 0; i < samples.size(); ++i)
        std::memcpy(&samples[i], data.data() + 2 * channels * i, 2);
    return samples;
}

/// Blocks of 33 bytes for 64 samples, as on the PlayStation; the channels take turns with them. What comes next is guessed from the two samples before, in one of
/// five ways, and the block only has what is wrong with that.
std::vector<std::int16_t> unpacked(std::span<const char> data, std::size_t channels, std::size_t count)
{
    constexpr std::size_t kBlock = 33;
    constexpr std::array<std::array<float, 2>, 5> kWays{{{0, 0}, {0.9375f, 0}, {1.796875f, -0.8125f}, {1.53125f, -0.859375f}, {1.90625f, -0.9375f}}};
    std::vector<std::int16_t> samples;
    samples.reserve(std::min(count, data.size() / (kBlock * channels) * 2 * (kBlock - 1)));
    float last = 0, before = 0;
    for (std::size_t at = 0; at + kBlock <= data.size(); at += kBlock * channels) {
        const auto head = static_cast<unsigned char>(data[at]);
        const auto& way = kWays[head >> 4 < static_cast<int>(kWays.size()) ? head >> 4 : 0];
        const float step = std::ldexp(4096.0f, -(head & 0xF));
        for (std::size_t i = 0; i < 2 * (kBlock - 1) && samples.size() < count; ++i) {
            const auto both = static_cast<unsigned char>(data[at + 1 + i / 2]);
            const int half = i % 2 == 0 ? both & 0xF : both >> 4;
            const float sample = static_cast<float>(half < 8 ? half : half - 16) * step + last * way[0] + before * way[1];
            before = std::exchange(last, sample);
            samples.push_back(static_cast<std::int16_t>(std::clamp(std::lround(sample), -32768L, 32767L)));
        }
    }
    return samples;
}

} // namespace

std::optional<BankSound> soundIn(std::span<const char> bank, std::string_view name)
{
    constexpr std::uint32_t kSlowest = 4000, kFastest = 192000; // samples per second
    constexpr std::size_t kMostChannels = 8;
    if (bank.size() < kHead || !says(bank, 0, "BANK"))
        return std::nullopt;
    std::size_t at = numberAt(bank, 4);
    for (std::uint32_t left = numberAt(bank, 12); left > 0; --left) {
        if (at > bank.size() || bank.size() - at < kRecord || !says(bank, at, "WAVE"))
            return std::nullopt;
        const std::size_t length = numberAt(bank, at + 4);
        if (length < kRecord || length > bank.size() - at)
            return std::nullopt;
        const char* const written = bank.data() + at + 12;
        if (compareNoCase(std::string_view(written, strnlen(written, kName)), name) != 0) {
            at += length;
            continue;
        }
        const std::uint32_t kind = numberAt(bank, at + 8), place = numberAt(bank, at + 44), size = numberAt(bank, at + 48);
        if (place > bank.size() || size > bank.size() - place || (kind == kPlain && length < kPlainRecord))
            return std::nullopt;
        const std::span<const char> data = bank.subspan(place, size);
        const std::uint32_t rate = numberAt(bank, at + (kind == kPlain ? 60 : 64));
        const std::size_t channels = kind == kPlain ? numberAt(bank, at + 68) : static_cast<unsigned char>(bank[at + 75]);
        if ((kind != kPlain && kind != kPacked) || rate < kSlowest || rate > kFastest || channels == 0 || channels > kMostChannels)
            return std::nullopt;
        return BankSound{rate, kind == kPlain ? plainSamples(data, channels) : unpacked(data, channels, numberAt(bank, at + 68))};
    }
    return std::nullopt;
}

} // namespace addon
