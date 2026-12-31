#include "OwnSettings.hpp"

#include "AddOns.hpp"
#include "CarLights.hpp"
#include "Electrics.hpp"
#include "Lights.hpp"
#include "Mirrors.hpp"

#include <windows.h>

#include <filesystem>
#include <map>
#include <optional>
#include <vector>

namespace addon {
namespace {

constexpr const char* kFile = "BlurAddOns.ini";
constexpr ULONGLONG kEvery = 1000; // milliseconds

} // namespace

void rememberOwnSettings(int car, std::string_view ini)
{
    rememberMirrors(car, ini);
    rememberLights(car, ini);
    rememberCarLights(car, ini);
    rememberElectrics(car, ini);
}

void readChangedSettings(int car)
{
    struct Known {
        ULONGLONG looked = 0;
        std::optional<std::filesystem::file_time_type> changed;
    };
    static std::map<int, Known> known;
    Known& last = known[car];
    const ULONGLONG now = GetTickCount64();
    if (now - last.looked < kEvery)
        return;
    const bool isFirst = last.looked == 0;
    last.looked = now;
    const auto changed = changedAt(car, kFile);
    if (!isFirst && changed && changed != last.changed)
        if (const std::optional<std::vector<char>> text = fileOf(car, kFile))
            rememberOwnSettings(car, {text->data(), text->size()});
    last.changed = changed;
}

} // namespace addon
