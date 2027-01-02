#pragma once
// Names of our own for the parts of a car. The game takes a name like e_HeadLight_TopLeft apart into what it is and where, and only knows its
// own 36 kinds. A part with another name is drawn and goes along with the one it hangs under, but nobody can move it. With these it can be
// moved like any other: e_EngineBlock, e_Needle_Speed, e_MirrorSurface_Left, and e_Extra_... for whatever else a car has. Some are lamps, which the
// plugin switches: e_HazardButton, e_CabinLight_Reading_Left, e_Siren_1 and so on, e_LowBeam_Left and e_HighBeam_Left (the game only has e_HeadLight_...,
// which is on with both), and every lamp of the game with a number behind its name, e_SignalLight_FrontLeft_1. e_Underglow_Front, _Back, _Left and _Right are where light falls
// on the road.

#include "game/Cars.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace addon {

/// What the game calls a part, in numbers.
struct PartNumbers {
    int kind, place;

    friend bool operator==(const PartNumbers&, const PartNumbers&) = default;
};

/// That part of a car, or null when it hasn't got it.
inline const blur::Part* partIn(const blur::CarParts& car, PartNumbers numbers)
{
    const blur::Part& found = car.parts[numbers.kind].places[numbers.place];
    return found.element != nullptr ? &found : nullptr;
}

/// The numbers for a name of our own, or nothing when it is none. The same name always has the same ones until the game ends. Only its letters
/// and digits count: "e_Needle_Speed" is "Needle Speed", too. From any thread.
std::optional<PartNumbers> numbersOfOwnPart(std::string_view name);

/// ... only when a 3D model or somebody else has used the name before. There is no room for names that nobody uses.
std::optional<PartNumbers> knownNumbersOfOwnPart(std::string_view name);

/// The same for any part of a car, also one that the game knows: "BrakeLight Left", "e_BrakeLight_Left", "Siren 1".
std::optional<PartNumbers> numbersOfPart(std::string_view name);
/// And the other way round, for a message: "brakelight left", "siren1".
std::string nameOfPart(PartNumbers part);

/// Several lamps of the same kind in one place have numbers: e_HeadLight_Left_1, e_HeadLight_Left_2. The game knows only the ones without a number.
struct NumberedLamp {
    PartNumbers part;
    int kind, place; ///< of the lamp without a number: headlight, left
    int number;
};

/// All that some 3D model has had so far, in the order of their numbers. From any thread.
std::vector<NumberedLamp> numberedLamps();

/// Whether these numbers belong to a lamp with a name of our own.
bool isOwnLamp(PartNumbers part);

/// All parts with names of our own that begin with these letters, "highbeam": those that some 3D model has had so far. From any thread.
std::vector<PartNumbers> ownPartsCalled(std::string_view letters);

/// Steps into the game where it reads the names. False when that fails.
bool hookPartNames();

} // namespace addon
