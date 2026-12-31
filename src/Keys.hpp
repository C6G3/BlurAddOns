#pragma once
// Names of keys ("F5", "N", "COMMA") with their Windows virtual key codes, also with others that are held down meanwhile: "Alt+N".

#include <optional>
#include <string_view>

namespace addon {

/// 0 when there is no such key. Upper and lower case are the same.
int keyCode(std::string_view name);

struct KeyPress {
    int code = 0; ///< 0: none
    bool shift = false, ctrl = false, alt = false;

    friend bool operator==(const KeyPress&, const KeyPress&) = default;
};

/// "Shift+N", or "none". Nothing when it makes no sense.
std::optional<KeyPress> keyPressIn(std::string_view text);

} // namespace addon
