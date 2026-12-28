#pragma once
// Names of our own for the parts of a car. The game takes a name like e_HeadLight_TopLeft apart into what it is and where, and only knows its
// own 36 kinds. A part with another name is drawn and goes along with the one it hangs under, but nobody can move it. With these it can be
// moved like any other: e_EngineBlock, e_Needle_Speed, e_MirrorSurface_Left, and e_Extra_... for whatever else a car has.

#include <optional>
#include <string_view>

namespace addon {

/// What the game calls a part, in numbers.
struct PartNumbers {
    int kind, place;

    friend bool operator==(const PartNumbers&, const PartNumbers&) = default;
};

/// The numbers for a name of our own, or nothing when it is none. The same name always has the same ones until the game ends. Only its letters
/// and digits count: "e_Needle_Speed" is "Needle Speed", too. From any thread.
std::optional<PartNumbers> numbersOfOwnPart(std::string_view name);

/// Steps into the game where it reads the names. False when that fails.
bool hookPartNames();

} // namespace addon
