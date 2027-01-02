#include "Keys.hpp"

#include "SettingsTree.hpp"
#include "Text.hpp"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <string>

namespace addon {
namespace {

using settings::takeUntil;
using settings::trimmed;

struct NamedKey {
    std::string_view name;
    int code;
};

constexpr NamedKey kNamedKeys[] = {
    {"BACKSPACE", VK_BACK}, {"TAB", VK_TAB}, {"ENTER", VK_RETURN}, {"SHIFT", VK_SHIFT}, {"CTRL", VK_CONTROL},
    {"ALT", VK_MENU}, {"CAPSLOCK", VK_CAPITAL}, {"SPACE", VK_SPACE}, {"PAGEUP", VK_PRIOR}, {"PAGEDOWN", VK_NEXT},
    {"END", VK_END}, {"HOME", VK_HOME}, {"LEFT", VK_LEFT}, {"UP", VK_UP}, {"RIGHT", VK_RIGHT}, {"DOWN", VK_DOWN},
    {"INSERT", VK_INSERT}, {"DELETE", VK_DELETE}, {"MULTIPLY", VK_MULTIPLY}, {"ADD", VK_ADD},
    {"SUBTRACT", VK_SUBTRACT}, {"DECIMAL", VK_DECIMAL}, {"DIVIDE", VK_DIVIDE}, {"TILDE", VK_OEM_3},
    {"MINUS", VK_OEM_MINUS}, {"PLUS", VK_OEM_PLUS}, {"COMMA", VK_OEM_COMMA}, {"PERIOD", VK_OEM_PERIOD}, {"SLASH", VK_OEM_2},
    {"MOUSE3", VK_MBUTTON}, {"MOUSE4", VK_XBUTTON1}, {"MOUSE5", VK_XBUTTON2},
};

} // namespace

int keyCode(std::string_view name)
{
    std::string upper(name);
    std::ranges::transform(upper, upper.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    if (upper.size() == 1 && std::isalnum(static_cast<unsigned char>(upper[0])))
        return upper[0]; // letters and digits are their own code
    const auto numbered = [&](std::string_view prefix, int first, int count, int start) {
        if (!upper.starts_with(prefix) || upper.size() == prefix.size() || upper.size() > prefix.size() + 2)
            return 0;
        int number = 0;
        for (const char c : upper.substr(prefix.size())) {
            if (!std::isdigit(static_cast<unsigned char>(c)))
                return 0;
            number = number * 10 + (c - '0');
        }
        return number >= start && number < start + count ? first + number - start : 0;
    };
    if (const int code = numbered("F", VK_F1, 24, 1))
        return code;
    if (const int code = numbered("NUMPAD", VK_NUMPAD0, 10, 0))
        return code;
    const auto* found = std::ranges::find(kNamedKeys, std::string_view(upper), &NamedKey::name);
    return found != std::end(kNamedKeys) ? found->code : 0;
}

std::optional<KeyPress> keyPressIn(std::string_view text)
{
    KeyPress press;
    if (compareNoCase(trimmed(text), "none") == 0)
        return press;
    while (text.find('+') != std::string_view::npos) {
        const int held = keyCode(trimmed(takeUntil(text, '+')));
        if (held != VK_SHIFT && held != VK_CONTROL && held != VK_MENU)
            return std::nullopt;
        (held == VK_SHIFT ? press.shift : held == VK_CONTROL ? press.ctrl : press.alt) = true;
    }
    press.code = keyCode(trimmed(text));
    return press.code != 0 ? std::optional(press) : std::nullopt;
}

} // namespace addon
