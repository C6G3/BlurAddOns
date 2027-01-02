#include "LightTalk.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iterator>
#include <type_traits>

namespace addon {
namespace {

constexpr std::array<char, 3> kMark{'B', 'A', 'L'};
constexpr std::uint8_t kVersion = 2; ///< who says something of another version isn't understood

constexpr float kAgain[] = {0.08f, 0.2f, 0.5f, 1}; ///< seconds from one time to the next after something has changed
constexpr float kReminder = 3;                      ///< ... and then, as long as anything is on
constexpr float kQuickest = 0.05f, kQuickestSpeed = 0.2f; ///< between two changes, and between two speeds of a part that goes round
constexpr float kBrightest = 10, kFastest = 36000;

template <class T>
void put(std::vector<std::byte>& bytes, const T& value)
{
    static_assert(std::is_trivially_copyable_v<T>);
    const auto* from = reinterpret_cast<const std::byte*>(&value);
    bytes.insert(bytes.end(), from, from + sizeof(value));
}

/// It comes from somebody one may not know: whatever isn't there is 0, and whatever can't be spoils it all.
class Reader {
public:
    explicit Reader(std::span<const std::byte> bytes) : m_bytes(bytes) {}

    template <class T>
    T get()
    {
        T value{};
        m_isGood = m_isGood && m_bytes.size() >= sizeof(T);
        if (m_isGood) {
            std::memcpy(&value, m_bytes.data(), sizeof(T));
            m_bytes = m_bytes.subspan(sizeof(T));
        }
        return value;
    }
    float number(float least, float most)
    {
        const auto value = get<float>();
        m_isGood = m_isGood && value >= least && value <= most; // also false for what isn't a number at all
        return m_isGood ? value : 0;
    }
    bool isGood() const { return m_isGood; }

private:
    std::span<const std::byte> m_bytes;
    bool m_isGood = true;
};

enum Flag : std::uint8_t { kUnderglow = 1, kSiren = 2, kHorn = 4, kHasUnderglow = 8, kHasStrength = 16, kHasColour = 32 };

/// 0: as the game has it, 1: off, 2: on.
std::uint8_t choiceOf(std::optional<bool> wanted) { return !wanted ? std::uint8_t{0} : *wanted ? std::uint8_t{2} : std::uint8_t{1}; }
std::optional<bool> wantedBy(int choice) { return choice == 0 ? std::nullopt : std::optional(choice == 2); }

Switches withoutSpeeds(Switches switches)
{
    switches.speeds = {};
    return switches;
}

/// Nobody has to be reminded of that.
bool isUsual(const LightNews& news)
{
    Switches usual;
    usual.sequences = news.switches.sequences; // they can be on all the time
    usual.rotations = news.switches.rotations;
    return withoutSpeeds(news.switches) == usual && usual.sequences == 0 && usual.rotations == 0;
}

} // namespace

std::uint32_t signatureOf(const CarLightSetup& setup)
{
    std::uint32_t signature = 2166136261u;
    const auto add = [&signature](const auto& value) {
        for (const std::byte one : std::as_bytes(std::span(&value, 1)))
            signature = (signature ^ static_cast<std::uint32_t>(one)) * 16777619u;
    };
    for (const Sequence& sequence : setup.sequences) {
        for (const PartNumbers& lamp : sequence.lamps)
            if (!isOwnLamp(lamp)) // the numbers of our own ones aren't the same on every PC
                add(lamp);
        for (const bool isOn : sequence.pattern)
            add(isOn);
        add(sequence.perSecond);
        add(sequence.lamps.size());
    }
    for (const Rotation& rotation : setup.rotations) {
        add(rotation.speed);
        add(rotation.axis);
    }
    return signature;
}

std::vector<std::byte> written(const LightNews& news, std::uint16_t count)
{
    const Switches& all = news.switches;
    std::vector<std::byte> out;
    put(out, kMark);
    put(out, kVersion);
    put(out, count);
    put(out, news.car);
    put(out, all.signal);
    put(out, static_cast<std::uint8_t>(choiceOf(all.headlights) | choiceOf(all.fogLights) << 2 | choiceOf(all.taillights) << 4 | choiceOf(all.highBeams) << 6));
    put(out, static_cast<std::uint8_t>((all.underglow ? kUnderglow : 0) | (all.siren ? kSiren : 0) | (all.horn ? kHorn : 0) | (news.hasUnderglow ? kHasUnderglow : 0)
                                       | (all.underglowStrength ? kHasStrength : 0) | (all.underglowColour ? kHasColour : 0)));
    put(out, all.sirenSound);
    put(out, all.underglowStrength.value_or(0));
    put(out, all.underglowColour.value_or(std::array<float, 3>{}));
    put(out, std::min(news.blinking, 3600.0f));
    put(out, std::fmod(news.time, 3600.0f));
    put(out, news.setup);
    put(out, all.sequences);
    put(out, all.rotations);
    for (const float speed : all.speeds)
        put(out, speed);
    return out;
}

void LightTalk::tell(const LightNews& own, float seconds, const Send& send)
{
    m_untilNext -= seconds;
    const bool isNew = !m_told || m_told->car != own.car || withoutSpeeds(m_told->switches) != withoutSpeeds(own.switches);
    const bool isFaster = !isNew && m_told->switches.speeds != own.switches.speeds;
    if (!m_told && isUsual(own))
        return;
    if (isNew) {
        ++m_count;
        m_times = 0;
        m_untilNext = std::min(m_untilNext, m_told ? kQuickest : 0);
        m_told = own;
    } else if (isFaster) {
        m_untilNext = std::min(m_untilNext, kQuickestSpeed);
    }
    if (m_untilNext > 0)
        return;
    if (m_times >= static_cast<int>(std::size(kAgain)) && !isFaster && isUsual(own)) {
        m_untilNext = kReminder;
        return;
    }
    if (isFaster)
        ++m_count;
    m_told = own;
    send(written(own, m_count));
    m_untilNext = m_times < static_cast<int>(std::size(kAgain)) ? kAgain[m_times] : kReminder;
    ++m_times;
}

std::optional<LightNews> LightTalk::hear(std::uint8_t sender, std::span<const std::byte> message)
{
    Reader in(message);
    if (in.get<std::remove_const_t<decltype(kMark)>>() != kMark || in.get<std::uint8_t>() != kVersion)
        return std::nullopt;
    const auto count = in.get<std::uint16_t>();
    LightNews news;
    Switches& all = news.switches;
    news.car = in.get<std::uint8_t>();
    const auto signal = in.get<std::uint8_t>(), beams = in.get<std::uint8_t>(), flags = in.get<std::uint8_t>();
    all.signal = static_cast<Signal>(signal);
    all.headlights = wantedBy(beams & 3);
    all.fogLights = wantedBy(beams >> 2 & 3);
    all.taillights = wantedBy(beams >> 4 & 3);
    all.highBeams = wantedBy(beams >> 6 & 3);
    all.underglow = (flags & kUnderglow) != 0;
    all.siren = (flags & kSiren) != 0;
    all.horn = (flags & kHorn) != 0;
    all.sirenSound = in.get<std::uint8_t>();
    news.hasUnderglow = (flags & kHasUnderglow) != 0;
    const float strength = in.number(0, kBrightest);
    std::array<float, 3> colour{};
    for (float& level : colour)
        level = in.number(0, 1);
    if ((flags & kHasStrength) != 0)
        all.underglowStrength = strength;
    if ((flags & kHasColour) != 0)
        all.underglowColour = colour;
    news.blinking = in.number(0, 3600);
    news.time = in.number(0, 3600);
    news.setup = in.get<std::uint32_t>();
    all.sequences = in.get<std::uint32_t>();
    all.rotations = in.get<std::uint32_t>();
    for (float& speed : all.speeds)
        speed = in.number(-kFastest, kFastest);
    if (!in.isGood() || signal > static_cast<std::uint8_t>(Signal::Hazard) || all.sirenSound > CarLightSetup::kMostSirens)
        return std::nullopt;

    const auto [last, isFirst] = m_heard.try_emplace(sender, count);
    if (!isFirst && static_cast<std::int16_t>(count - last->second) < 0)
        return std::nullopt;
    last->second = count;
    return news;
}

void LightTalk::forget()
{
    m_told.reset();
    m_heard.clear();
    m_times = 0;
    m_untilNext = 0;
}

} // namespace addon
