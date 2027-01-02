#include "Settings.hpp"

#include "Keys.hpp"
#include "Log.hpp"
#include "SettingsTree.hpp"

#include <windows.h>

#include <format>
#include <optional>
#include <stdexcept>
#include <string>

namespace addon {

Settings loadSettings(const std::filesystem::path& pluginFile, std::string_view first)
{
    Settings settings;
    wchar_t game[MAX_PATH] = L"";
    GetModuleFileNameW(nullptr, game, MAX_PATH);
    settings.addOns = {std::filesystem::path(game).parent_path() / "addons"};
    if (const std::filesystem::path beside = pluginFile.parent_path() / "addons"; beside != settings.addOns.front())
        settings.addOns.push_back(beside);
    settings.cache = settings.addOns.front() / "_cache";
    settings.archive = std::filesystem::path(game).parent_path() / "cache" / "root.pak";

    const std::filesystem::path file = std::filesystem::path(pluginFile).replace_extension(L".json");
    const settings::Complain complain = [&file](const std::string& problem) { warning("{}, {}.", file.filename().string(), problem); };
    if (!first.empty() && !settings::create(file, first, complain))
        warning("{} can't be written.", file.string());
    const std::optional<settings::Node> tree = settings::read(settings::contentOf(file), complain);
    settings::Group all(tree ? &*tree : nullptr, "", complain);

    settings::Group cars = all.group("cars");
    cars.read("any_event", settings.anyEvent);
    cars.finish();

    settings::Group lan = all.group("lan");
    int megabytes = static_cast<int>(settings.maxSize >> 20), port = settings.port;
    lan.read("send", settings.send);
    lan.read("receive", settings.receive);
    lan.read("lamps", settings.lamps);
    lan.read("max_size", megabytes, 1, 500);
    lan.read("port", port, 1, 65535);
    lan.finish();
    settings.maxSize = static_cast<std::uint32_t>(megabytes) << 20;
    settings.port = static_cast<std::uint16_t>(port);

    constexpr std::string_view kKeyNames[kControls] = {"left", "right", "hazard", "headlights", "fog_lights", "underglow", "horn", "siren", "siren_sound", "flash"}; // by Control
    settings::Group keys = all.group("keys");
    for (std::size_t i = 0; i < kControls; ++i)
        keys.with(kKeyNames[i], [&](const settings::Node& node) {
            const std::string name = settings::textIn(node);
            const std::optional<KeyPress> press = keyPressIn(name);
            if (!press)
                throw std::runtime_error(std::format("there is no key \"{}\"", name));
            settings.keys.keys[i] = *press;
        });
    keys.finish();
    all.finish();
    return settings;
}

} // namespace addon
