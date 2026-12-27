#pragma once
// Puts something right that the makers of the game got wrong, for every car: after a hit its damaged lamps flicker for a moment, and then all of
// them stayed on, brake and reversing lamps too, until the next time one brakes or goes backwards. After a repair they shone as if nothing had
// ever happened.

namespace addon {

/// Returns false when the plugin can't step into the function.
bool hookLamps();

} // namespace addon
