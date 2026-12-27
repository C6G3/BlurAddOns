#pragma once
// After a race the game comes back to its menus, and at times it stays on the loading screen for good. That is a mistake of its own, and
// it happens above all after a race with others. This puts it right.

namespace addon {

/// Steps into the game where it looks after what is being loaded. Returns false when that fails.
bool hookLoading();

} // namespace addon
