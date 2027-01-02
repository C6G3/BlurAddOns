#include "PartNames.hpp"

#include "Hook.hpp"
#include "Log.hpp"
#include "game/Addresses.hpp"
#include "game/Textures.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <map>
#include <mutex>
#include <span>
#include <string>

namespace addon {
namespace {

constexpr std::string_view kOwnKinds[] = {"engineblock", "needle", "mirrorsurface", "extra", "underglow"};
constexpr std::string_view kOwnLamps[] = {"hazardbutton", "siren", "lowbeam", "highbeam", "cabinlight"};

struct Named {
    std::string_view name; ///< its letters
    int number;
};
/// Those of the game.
constexpr Named kKinds[] = {
    {"bonnet", 9},        {"boot", 10},          {"door", 11},           {"wing", 12},         {"bumper", 13},        {"mirror", 14},
    {"exhaust", 15},      {"licenseplate", 16},  {"steeringwheel", 17},  {"handbrake", 18},    {"gearstick", 19},     {"paddleshift", 20},
    {"signalstalk", 21},  {"window", 22},        {"windowinterior", 23}, {"wiper", 24},        {"headlight", 26},     {"rearlight", 27},
    {"foglight", 28},     {"brakelight", 29},    {"reverselight", 30},   {"runninglight", 31}, {"signallight", 32},   {"rearandbrakelight", 33},
    {"headlightcover", 34}, {"foglightcover", 35}, {"rearlightcover", 36},
};
constexpr Named kPlacesOfGame[] = {
    {"", 0},      {"frontleft", 1}, {"frontright", 2}, {"backleft", 3}, {"backright", 4}, {"left", 5},    {"right", 6},      {"centre", 7},
    {"front", 8}, {"back", 9},      {"top", 10},       {"topleft", 11}, {"topright", 12}, {"bottom", 13}, {"bottomleft", 14}, {"bottomright", 15},
};

/// Kinds of the game that it only draws, and nothing more: levers in the cabin. Its own cars have at most one that is left, right or nowhere in
/// particular; no car has a handbrake at the top left. The first of these places are free, up to the sixteenth.
constexpr int kFirstFree = 7, kPlaces = 16;
constexpr int kLastFree[] = {1, 2, 3, 4}; ///< when those are gone: front left and so on, where no lever is either
constexpr int kLevers[] = {20, 19, 18, 21}; // paddle, gear lever, handbrake, stalk

/// "e_Needle_Speed" and "Needle Speed" are both "needlespeed".
std::string lettersOf(std::string_view name)
{
    if (name.starts_with("e_") || name.starts_with("E_"))
        name.remove_prefix(2);
    std::string letters;
    for (const unsigned char c : name)
        if (std::isalnum(c) != 0)
            letters += static_cast<char>(std::tolower(c));
    return letters;
}

bool isOneOf(std::span<const std::string_view> kinds, std::string_view letters)
{
    return std::ranges::any_of(kinds, [&](std::string_view kind) { return letters.starts_with(kind); });
}

/// "headlightleft2": a lamp of the game's with a number behind it. `part` is still open.
std::optional<NumberedLamp> numberedLampIn(std::string_view letters)
{
    constexpr int kHeadLight = 26, kRearAndBrakeLight = 33;
    const std::size_t end = letters.find_last_not_of("0123456789") + 1;
    int number = 0;
    for (const char digit : letters.substr(end))
        number = std::min(number * 10 + (digit - '0'), 1000);
    if (end == letters.size() || number < 1 || number > 99)
        return std::nullopt;
    for (const Named& kind : kKinds)
        for (const Named& place : kPlacesOfGame)
            if (kind.number >= kHeadLight && kind.number <= kRearAndBrakeLight && letters.starts_with(kind.name) && letters.substr(0, end).substr(kind.name.size()) == place.name)
                return NumberedLamp{{}, kind.number, place.number, number};
    return std::nullopt;
}
bool isOwnLampName(std::string_view letters) { return isOneOf(kOwnLamps, letters) || numberedLampIn(letters); }

/// All that anybody has asked for so far.
struct Known {
    std::mutex mutex;
    std::map<std::string, PartNumbers, std::less<>> parts;
    std::vector<NumberedLamp> numbered;
} g_known;

/// The next pair of numbers that nobody has.
std::optional<PartNumbers> freeNumbers(int taken)
{
    constexpr int kEach = kPlaces - kFirstFree, kAll = kEach * static_cast<int>(std::size(kLevers)), kMore = static_cast<int>(std::size(kLastFree));
    if (taken < kAll)
        return PartNumbers{kLevers[taken / kEach], kFirstFree + taken % kEach};
    taken -= kAll;
    if (taken >= kMore * static_cast<int>(std::size(kLevers)))
        return std::nullopt;
    return PartNumbers{kLevers[taken / kMore], kLastFree[taken % kMore]};
}

int(__fastcall* g_readPartName)(void*, void*, blur::Text, int*, int*) = nullptr;

int __fastcall onReadPartName(void* names, void* unused, blur::Text name, int* kind, int* place)
{
    const std::string own(name.get()); // the game's function throws the text away
    const int result = g_readPartName(names, unused, name, kind, place);
    // (Of a lamp with a number the game knows what it is, but not where.)
    if (*kind == 0 || numberedLampIn(lettersOf(own)))
        if (const std::optional<PartNumbers> numbers = numbersOfOwnPart(own)) {
            *kind = numbers->kind;
            *place = numbers->place;
        }
    return result;
}

int(__fastcall* g_findInText)(const blur::Text*, void*, const char*, int) = nullptr;

/// Without this our own lamps would be as bright as whatever is drawn before them.
int __fastcall onFindInText(const blur::Text* text, void* unused, const char* wanted, int from)
{
    const int found = g_findInText(text, unused, wanted, from);
    const bool isAboutLamps = reinterpret_cast<std::uintptr_t>(wanted) == blur::address::kLastOfLamps;
    return found == -1 && isAboutLamps && isOwnLampName(lettersOf(text->get())) ? 0 : found;
}

} // namespace

std::optional<PartNumbers> numbersOfOwnPart(std::string_view name)
{
    std::string key = lettersOf(name);
    if (!isOneOf(kOwnKinds, key) && !isOwnLampName(key))
        return std::nullopt;

    const std::lock_guard lock(g_known.mutex);
    if (const auto found = g_known.parts.find(key); found != g_known.parts.end())
        return found->second;
    const std::optional<PartNumbers> numbers = freeNumbers(static_cast<int>(g_known.parts.size()));
    if (!numbers) {
        warning("There are too many parts with names of our own; \"{}\" stays where it is.", name);
        return std::nullopt;
    }
    if (std::optional<NumberedLamp> lamp = numberedLampIn(key)) {
        lamp->part = *numbers;
        g_known.numbered.push_back(*lamp);
        std::ranges::stable_sort(g_known.numbered, {}, &NumberedLamp::number);
    }
    return g_known.parts.emplace(std::move(key), *numbers).first->second;
}

std::optional<PartNumbers> numbersOfPart(std::string_view name)
{
    const std::string letters = lettersOf(name);
    for (const Named& kind : kKinds)
        for (const Named& place : kPlacesOfGame)
            if (letters.starts_with(kind.name) && std::string_view(letters).substr(kind.name.size()) == place.name)
                return PartNumbers{kind.number, place.number};
    return numbersOfOwnPart(name);
}

std::string nameOfPart(PartNumbers part)
{
    {
        const std::lock_guard lock(g_known.mutex);
        for (const auto& [letters, numbers] : g_known.parts)
            if (numbers == part)
                return letters;
    }
    const auto called = [](std::span<const Named> all, int number) {
        const auto found = std::ranges::find(all, number, &Named::number);
        return found != all.end() ? std::string(found->name) : std::to_string(number);
    };
    const std::string kind = called(kKinds, part.kind), place = called(kPlacesOfGame, part.place);
    return place.empty() ? kind : kind + " " + place;
}

bool isOwnLamp(PartNumbers part)
{
    if (std::ranges::find(kLevers, part.kind) == std::end(kLevers))
        return false;
    const std::lock_guard lock(g_known.mutex);
    return std::ranges::any_of(g_known.parts, [part](const auto& known) { return known.second == part && isOwnLampName(known.first); });
}

std::vector<NumberedLamp> numberedLamps()
{
    const std::lock_guard lock(g_known.mutex);
    return g_known.numbered;
}

std::vector<PartNumbers> ownPartsCalled(std::string_view letters)
{
    const std::lock_guard lock(g_known.mutex);
    std::vector<PartNumbers> found;
    for (auto known = g_known.parts.lower_bound(letters); known != g_known.parts.end() && known->first.starts_with(letters); ++known)
        found.push_back(known->second);
    return found;
}

std::optional<PartNumbers> knownNumbersOfOwnPart(std::string_view name)
{
    const std::string key = lettersOf(name);
    const std::lock_guard lock(g_known.mutex);
    const auto found = g_known.parts.find(key);
    return found != g_known.parts.end() ? std::optional(found->second) : std::nullopt;
}

bool hookPartNames()
{
    return hook(blur::address::kReadPartName, &onReadPartName, g_readPartName) && hook(blur::address::kFindInText, &onFindInText, g_findInText);
}

} // namespace addon
