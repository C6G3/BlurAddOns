#include "Settings.hpp"

#include "Log.hpp"
#include "Text.hpp"

#include <windows.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

namespace addon {

void createSettings(const std::filesystem::path& pluginFile, std::string_view text)
{
    const std::filesystem::path ini = std::filesystem::path(pluginFile).replace_extension(L".ini");
    std::error_code ignored;
    if (text.empty() || std::filesystem::exists(ini, ignored))
        return;
    if (!std::ofstream(ini, std::ios::binary).write(text.data(), static_cast<std::streamsize>(text.size())))
        warning("{} can't be written", ini.string());
}

Settings loadSettings(const std::filesystem::path& pluginFile)
{
    Settings settings;
    wchar_t game[MAX_PATH] = L"";
    GetModuleFileNameW(nullptr, game, MAX_PATH);
    settings.addOns = {std::filesystem::path(game).parent_path() / "addons"};
    if (const std::filesystem::path beside = pluginFile.parent_path() / "addons"; beside != settings.addOns.front())
        settings.addOns.push_back(beside);
    settings.cache = settings.addOns.front() / "_cache";
    settings.archive = std::filesystem::path(game).parent_path() / "cache" / "root.pak";

    const std::wstring ini = std::filesystem::path(pluginFile).replace_extension(L".ini").wstring();
    const auto number = [&ini](const wchar_t* section, const wchar_t* key, int fallback, int least, int most) {
        return std::clamp(static_cast<int>(GetPrivateProfileIntW(section, key, fallback, ini.c_str())), least, most);
    };
    settings.anyEvent = number(L"Cars", L"AnyEvent", 1, 0, 1) != 0;
    settings.send = number(L"LAN", L"Send", 1, 0, 1) != 0;
    settings.receive = number(L"LAN", L"Receive", 1, 0, 1) != 0;
    settings.lamps = number(L"LAN", L"Lamps", 1, 0, 1) != 0;
    settings.maxSize = static_cast<std::uint32_t>(number(L"LAN", L"MaxSize", 100, 1, 500)) << 20;
    settings.port = static_cast<std::uint16_t>(number(L"LAN", L"Port", 20105, 1, 65535));

    constexpr const wchar_t* kKeyNames[kControls] = {L"Left", L"Right", L"Hazard", L"Headlights", L"FogLights", L"Underglow", L"Horn", L"Siren"};
    for (std::size_t i = 0; i < kControls; ++i) {
        wchar_t written[64] = L"";
        GetPrivateProfileStringW(L"Keys", kKeyNames[i], L"", written, static_cast<DWORD>(std::size(written)), ini.c_str());
        std::string text; // only the names of keys make sense
        for (const wchar_t letter : std::wstring_view(written).substr(0, std::wstring_view(written).find(L';')))
            text += letter < 128 ? static_cast<char>(letter) : '?';
        if (trimmed(text).empty())
            continue;
        if (const std::optional<KeyPress> press = keyPressIn(trimmed(text)))
            settings.keys.keys[i] = *press;
        else
            warning("BlurAddOns.ini, [Keys]: there is no key \"{}\".", text);
    }
    return settings;
}

} // namespace addon
