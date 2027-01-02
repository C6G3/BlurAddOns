#include "Controls.hpp"

#include "Hook.hpp"
#include "game/Addresses.hpp"

#include <windows.h>

#include <algorithm>
#include <mutex>
#include <optional>
#include <vector>

namespace addon {
namespace {

ControlKeys g_keys;

std::mutex g_mutex; ///< for these
struct Press {
    Control control;
    ULONGLONG when;
};
std::vector<Press> g_presses;
std::array<int, kControls> g_downKeys{}; ///< for each Control the key that is down. 0: none

LRESULT(__fastcall* g_windowMessage)(void*, void*, HWND, UINT, WPARAM, LPARAM) = nullptr;

/// The free camera of BlurAdvancedCamera has keys of its own.
bool isTaken(int key)
{
    const HMODULE camera = GetModuleHandleW(L"BlurAdvancedCamera.asi");
    const auto uses = camera != nullptr ? reinterpret_cast<int(__cdecl*)(int)>(GetProcAddress(camera, "BlurAdvancedCameraUses")) : nullptr;
    return uses != nullptr && uses(key) != 0;
}

/// Alt+N counts for what has just that; when there is no such thing, for what is on N alone. So one can indicate while he holds another key.
std::optional<Control> controlFor(int key)
{
    const auto isDown = [](int code) { return (GetKeyState(code) & 0x8000) != 0; };
    const KeyPress now{key, isDown(VK_SHIFT), isDown(VK_CONTROL), isDown(VK_MENU)};
    for (const KeyPress& wanted : {now, KeyPress{key}})
        if (const auto found = std::ranges::find(g_keys.keys, wanted); found != g_keys.keys.end())
            return static_cast<Control>(found - g_keys.keys.begin());
    return std::nullopt;
}

LRESULT __fastcall onWindowMessage(void* window, void* unused, HWND handle, UINT message, WPARAM wParam, LPARAM lParam)
{
    const int key = static_cast<int>(wParam);
    if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN) && (HIWORD(lParam) & KF_REPEAT) == 0) {
        if (const std::optional<Control> control = controlFor(key); control && !isTaken(key)) {
            const std::lock_guard lock(g_mutex);
            g_presses.push_back({*control, GetTickCount64()});
            g_downKeys[static_cast<std::size_t>(*control)] = key;
        }
    } else if ((message == WM_KEYUP || message == WM_SYSKEYUP) || message == WM_KILLFOCUS) {
        const std::lock_guard lock(g_mutex);
        for (int& down : g_downKeys)
            if (message == WM_KILLFOCUS || key == down)
                down = 0;
    } else if (message == WM_SYSCHAR && controlFor(static_cast<int>(VkKeyScanW(static_cast<wchar_t>(wParam)) & 0xFF))) {
        return 0; // otherwise Windows looks for a menu with this letter, and beeps
    }
    return g_windowMessage(window, unused, handle, message, wParam, lParam);
}

} // namespace

bool hookControls(const ControlKeys& keys)
{
    g_keys = keys;
    return hook(blur::address::kWindowMessage, &onWindowMessage, g_windowMessage);
}

Pressed takePressed()
{
    constexpr ULONGLONG kFresh = 300; // milliseconds: what is older was meant for a menu
    const std::lock_guard lock(g_mutex);
    Pressed pressed;
    const ULONGLONG now = GetTickCount64();
    for (const Press& press : g_presses)
        if (now - press.when < kFresh)
            pressed.once[static_cast<std::size_t>(press.control)] = !pressed.once[static_cast<std::size_t>(press.control)];
    g_presses.clear();
    std::ranges::transform(g_downKeys, pressed.isDown.begin(), [](int key) { return key != 0; });
    return pressed;
}

} // namespace addon
