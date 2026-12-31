#pragma once
// electrics.values: one table with values for the car that the player drives, for all languages. The game's own numbers stand in there, what the
// plugin can switch, and whatever a script, a page, another plugin or the car's BlurAddOns.ini puts in. Everybody can read everything. The last one who
// writes is right. In another car the table begins anew.

#include "Value.hpp"
#include "game/Cars.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace addon {

/// Nothing when there is none. "beacon.speed" is what is called speed in the table beacon. From any thread, as all below.
std::optional<Value> electric(std::string_view name);

enum class Wrote { Yes, ReadOnly, NoRoom };
/// Nothing as a value takes it out. On the way to "beacon.speed" a table beacon is made when there is none.
Wrote setElectric(std::string_view name, Value value);

/// A table with all that has changed after `version`; what is gone is nothing in there. `version` is the newest one then. 0 gives everything.
Value electricsSince(std::uint32_t& version);

/// Notes what stands in the section [Values] of the BlurAddOns.ini of a car: its first values.
void rememberElectrics(int car, std::string_view ini);

/// Once per picture of a race: what the car does now. Null: there is no car.
void updateElectrics(const blur::Vehicle* vehicle, float seconds);

} // namespace addon
