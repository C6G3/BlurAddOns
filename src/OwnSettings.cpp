#include "OwnSettings.hpp"

#include "AddOns.hpp"
#include "CarLights.hpp"
#include "Electrics.hpp"
#include "Lights.hpp"
#include "Log.hpp"
#include "Mirrors.hpp"

#include <windows.h>

#include <filesystem>
#include <map>
#include <stdexcept>
#include <utility>

namespace addon {
namespace {

ShiftStyle shiftStyleIn(const settings::Node& node)
{
    for (const auto& [name, style] : kShiftStyles)
        if (settings::lettersOf(settings::textIn(node)) == settings::lettersOf(name))
            return style;
    std::string all;
    for (const auto& [name, style] : kShiftStyles)
        all += (all.empty() ? "\"" : ", \"") + std::string(name) + "\"";
    throw std::runtime_error("it should be one of " + all);
}

std::optional<std::string> contentOf(int car)
{
    const std::optional<std::vector<char>> content = fileOf(car, kSettingsFile);
    return content ? std::optional(std::string(content->begin(), content->end())) : std::nullopt;
}

} // namespace

std::optional<OwnSettings> ownSettingsIn(const std::optional<std::string>& json, const settings::Complain& complain)
{
    const std::optional<settings::Node> tree = settings::read(json, complain);
    if (!tree)
        return std::nullopt;
    OwnSettings own;
    settings::Group file(&*tree, "", complain);

    settings::Group about = file.group("addon");
    about.read("id", own.id);
    about.read("stand_in", own.standIn);
    about.read("share", own.isShared);
    about.finish();

    settings::Group lights = file.group("lights");
    own.cabin = lightsIn(lights.group("cabin"));
    own.lights = carLightsIn(lights, file);
    lights.finish();

    own.mirrors = mirrorsIn(file.group("mirrors"));
    settings::Group driver = file.group("driver");
    driver.with("shift", [&own](const settings::Node& node) { own.shift = shiftStyleIn(node); });
    driver.finish();
    if (const settings::Node* const values = file.find("values"); values != nullptr)
        if (const Value all = Value::from(*values); const Value::Table* const table = all.as<Value::Table>())
            own.values = *table;
    file.finish();
    return own;
}

void rememberOwnSettings(int car, OwnSettings settings)
{
    rememberMirrors(car, std::move(settings.mirrors));
    rememberLights(car, std::move(settings.cabin));
    rememberElectrics(car, std::move(settings.values));
    rememberVisitorSettings(car, std::move(settings));
}

void rememberVisitorSettings(int car, OwnSettings settings)
{
    rememberCarLights(car, std::move(settings.lights));
    rememberDriver(car, settings.shift);
}

void readChangedSettings(int car)
{
    constexpr ULONGLONG kEvery = 1000; // milliseconds
    using Time = std::optional<std::filesystem::file_time_type>;
    struct Known {
        ULONGLONG looked = 0;
        Time changed;
    };
    static std::map<int, Known> known;
    Known& last = known[car];
    const ULONGLONG now = GetTickCount64();
    if (now - last.looked < kEvery)
        return;
    const bool isFirst = last.looked == 0;
    last.looked = now;
    const Time changed = changedAt(car, kSettingsFile);
    if (std::exchange(last.changed, changed) == changed || isFirst)
        return;
    const auto complain = [car](const std::string& problem) { warning("The changed settings of car {}: {}.", car, problem); };
    if (std::optional<OwnSettings> settings = ownSettingsIn(contentOf(car), complain))
        rememberOwnSettings(car, std::move(*settings));
}

} // namespace addon
