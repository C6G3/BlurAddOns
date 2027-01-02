#pragma once
// The lamps of the cars that the game itself doesn't switch: indicators and hazards, headlights and fog lights on and off, the light below a car. What
// each car does stands here once, for this PC's player and for the others in a local network.

#include "CarLightSetup.hpp"
#include "Lights.hpp"
#include "Value.hpp"
#include "game/Cars.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace addon {

enum class Signal : std::uint8_t { None, Left, Right, Hazard };

/// What the driver of a car has switched on.
struct Switches {
    Signal signal = Signal::None;
    std::optional<bool> headlights, highBeams, fogLights, taillights; ///< nothing: as the game has them
    bool underglow = false;
    bool siren = false, horn = false; ///< of the siren the lamps: its sound is a thing of its own
    bool flash = false; ///< he pulls the lever: the high beam is lit for as long
    std::uint8_t sirenSound = 0; ///< which of CarLightSetup::sirens one hears, from 1 on. 0: none
    std::optional<float> underglowStrength; ///< nothing: what the file of the car says
    std::optional<Colour> underglowColour;
    std::uint32_t sequences = 0, rotations = 0; ///< which patterns of the siren run, and which parts turn: a bit for each in CarLightSetup
    std::array<float, 8> speeds{};              ///< of the first rotations, when a value says how fast they are

    friend bool operator==(const Switches&, const Switches&) = default;
};

/// Notes what the BlurAddOns.json of a car says about its lamps. From any thread.
void rememberCarLights(int car, CarLightSetup setup);

/// Of the player's own car.
Switches ownSwitches();
void setOwnSwitches(const Switches& switches);

/// One thing of it, by its name: "left", "right", "hazard", "headlights", "high beams", "fog lights", "taillights", "underglow", "siren", "horn" or "flash". 1 when it is on afterwards, 0 when it
/// is off, -1 when there is no such thing, or no car. From any thread.
int switchInCar(std::string_view what, Switch how);

/// Which of its sounds the siren plays, from 1 on. 0: it is silent. Nothing: the car has no sound for it, or there is no car. With a number it plays that one.
std::optional<int> soundOfSiren(std::optional<int> wanted = {});

/// Whether the lamps of its indicators are lit at this moment.
struct Blink {
    bool isLeftOn = false, isRightOn = false;
};
Blink ownBlink();

/// Which patterns of its siren are lit at this moment, in the order of CarLightSetup::sequences.
std::vector<bool> ownSirenLamps();

/// Whether a lamp belongs to the car whose lights the player of this PC switches. From any thread.
bool isLampOfDriver(const blur::Part& part);

/// What one can turn up and down, as it is without anybody doing so: "underglow_strength" and "underglow_colour", which are in electrics.values.
std::vector<std::pair<std::string, Value>> ownDials();

/// Steps into the game where it switches the lamps of cars. False when that fails. `isTogether`: the players of a race in their own network see and
/// hear what each of them switches on.
bool hookCarLights(bool isTogether);

} // namespace addon
