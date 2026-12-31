#include "Horns.hpp"

#include "AddOns.hpp"
#include "CarSounds.hpp"
#include "FileTree.hpp"
#include "Log.hpp"

#include <windows.h>

#include <algorithm>
#include <format>
#include <mutex>
#include <optional>
#include <utility>

namespace addon {
namespace {

BuiltInSounds g_builtIn;
CarSounds g_sounds; ///< only for the thread that works out the picture
ULONGLONG g_last = 0;

std::mutex g_mutex; ///< for this one
std::vector<int> g_changed;

std::string keyOf(int car, const std::string& file) { return std::format("{}|{}", car, file); }

/// Out of the folder "audio" of the car's add-on, or of the player's own; or one of the plugin's.
void load(const std::string& key, int car, const std::string& file)
{
    const auto tree = fileTree();
    const std::optional<std::string> place = tree->find(nameInTree(car), "audio", file);
    if (const std::optional<std::vector<char>> content = place ? tree->read(*place) : std::nullopt) {
        g_sounds.add(key, *content);
        return;
    }
    const auto own = g_builtIn.find(file);
    if (own == g_builtIn.end())
        warning("Car {}: there is no sound {}.", car, file);
    g_sounds.add(key, own != g_builtIn.end() ? own->second : std::span<const char>());
}

} // namespace

void useBuiltInSounds(BuiltInSounds sounds) { g_builtIn = std::move(sounds); }

void soundHorns(const std::vector<Sounding>& horns, const std::vector<Click>& clicks, const Frame& camera)
{
    constexpr float kSound = 343; // metres per second
    std::vector<int> changed;
    {
        const std::lock_guard lock(g_mutex);
        changed.swap(g_changed);
    }
    for (const int car : changed)
        g_sounds.forget(keyOf(car, ""));
    const auto keyFor = [](const Sounding& sound) {
        std::string key = keyOf(sound.car, sound.file);
        if (!g_sounds.has(key))
            load(key, sound.car, sound.file);
        return key;
    };
    const auto isHeard = [](const Sounding& sound) { return !sound.file.empty() && sound.volume > 0; };
    for (const Click& click : clicks)
        if (isHeard(click))
            g_sounds.playOnce(keyFor(click), heardFrom(camera, click.place, click.volume));
    for (const Sounding& horn : horns) {
        if (!isHeard(horn))
            continue;
        const std::string key = keyFor(horn);
        Heard heard = heardFrom(camera, horn.place, horn.volume);
        heard.pitch = kSound / (kSound - std::clamp(horn.comingCloser, -100.0f, 100.0f));
        g_sounds.keepPlaying(horn.owner, key, heard);
    }
    g_sounds.update();
    g_last = GetTickCount64();
}

void quietHorns()
{
    constexpr ULONGLONG kPause = 200; // milliseconds without a picture of a race
    if (GetTickCount64() - g_last > kPause)
        g_sounds.update();
}

void forgetSoundsOf(int car)
{
    const std::lock_guard lock(g_mutex);
    g_changed.push_back(car);
}

} // namespace addon
