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
#include <string>

namespace addon {
namespace {

constexpr std::string_view kOwnKinds[] = {"engineblock", "needle", "mirrorsurface", "extra"};

/// Kinds of the game that it only draws, and nothing more: levers in the cabin. Its own cars have at most one that is left, right or nowhere in
/// particular; no car has a handbrake at the top left. The first of these places are free, up to the sixteenth.
constexpr int kFirstFree = 7, kPlaces = 16;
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

/// The next pair of numbers that nobody has.
std::optional<PartNumbers> freeNumbers(int taken)
{
    constexpr int kEach = kPlaces - kFirstFree;
    if (taken >= kEach * static_cast<int>(std::size(kLevers)))
        return std::nullopt;
    return PartNumbers{kLevers[taken / kEach], kFirstFree + taken % kEach};
}

int(__fastcall* g_readPartName)(void*, void*, blur::Text, int*, int*) = nullptr;

int __fastcall onReadPartName(void* names, void* unused, blur::Text name, int* kind, int* place)
{
    const std::string own(name.get()); // the game's function throws the text away
    const int result = g_readPartName(names, unused, name, kind, place);
    if (*kind == 0)
        if (const std::optional<PartNumbers> numbers = numbersOfOwnPart(own)) {
            *kind = numbers->kind;
            *place = numbers->place;
        }
    return result;
}

} // namespace

std::optional<PartNumbers> numbersOfOwnPart(std::string_view name)
{
    std::string key = lettersOf(name);
    if (std::ranges::none_of(kOwnKinds, [&](std::string_view kind) { return key.starts_with(kind); }))
        return std::nullopt;

    static std::mutex mutex;
    static std::map<std::string, PartNumbers, std::less<>> known;
    const std::lock_guard lock(mutex);
    if (const auto found = known.find(key); found != known.end())
        return found->second;
    const std::optional<PartNumbers> numbers = freeNumbers(static_cast<int>(known.size()));
    if (!numbers) {
        warning("There are too many parts with names of our own; \"{}\" stays where it is.", name);
        return std::nullopt;
    }
    return known.emplace(std::move(key), *numbers).first->second;
}

bool hookPartNames() { return hook(blur::address::kReadPartName, &onReadPartName, g_readPartName); }

} // namespace addon
