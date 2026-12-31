#pragma once
// At times the game stays on the loading screen for good: after a race, above all one with others, and when a race starts while the menus are still
// getting ready. These are two mistakes of its own. This puts them right.

namespace addon {

/// Steps into the game where it looks after what is being loaded. Returns false when that fails.
bool hookLoading();

} // namespace addon
