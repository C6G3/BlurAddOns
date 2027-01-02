#include "Horns.hpp"

#include "AddOns.hpp"
#include "FileTree.hpp"
#include "GameSiren.hpp"
#include "Log.hpp"
#include "WavSounds.hpp"

#include <windows.h>

#include <algorithm>
#include <format>
#include <mutex>
#include <optional>
#include <utility>

namespace addon {
namespace {

BuiltInSounds g_builtIn;
wav::Player g_sounds([](const std::string& problem) { warning("{}", problem); }); ///< only for the thread that works out the picture
ULONGLONG g_last = 0;

std::mutex g_mutex; ///< for this one
std::vector<int> g_changed;

std::string keyOf(int car, const std::string& file) { return std::format("{}|{}", car, file); }

/// Out of the folder "audio" of the car's add-on, or of the player's own; or one of the plugin's, or a siren of the game. The car of another player has come
/// with its sounds (CarFiles.hpp), and with a file of this player it would sound like something else.
void load(const std::string& key, int car, const std::string& file)
{
    std::optional<std::vector<char>> content;
    const bool isOfGame = isGameSiren(file);
    if (isOfGame) {
        content = gameSiren(file);
        if (content->empty())
            warning("The game has no {} (audio\\env_siren.baf). One hears the siren of the plugin instead.", file);
    } else if (isVisitor(car)) {
        content = fileOf(car, "audio\\" + file);
    } else {
        const auto tree = fileTree();
        if (const std::optional<std::string> place = tree->find(nameInTree(car), "audio", file))
            content = tree->read(*place);
    }
    if (content && !content->empty()) {
        g_sounds.add(key, *content);
        return;
    }
    const auto own = g_builtIn.find(isOfGame ? "wail.wav" : file);
    if (own == g_builtIn.end())
        warning("Car {}: there is no sound {}.", car, file);
    g_sounds.add(key, own != g_builtIn.end() ? own->second : std::span<const char>());
}

/// `volume` is that of a sound which is near.
wav::Heard heardFrom(const Frame& camera, const Vec3& place, float volume)
{
    constexpr float kNear = 8; // metres. Twice as far away it is half as loud
    const Vec3 way = place - camera.place;
    return {volume * std::min(kNear / std::max(length(way), kNear), 1.0f), dot(normalized(way, camera.forward), camera.right)};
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
            g_sounds.play(keyFor(click), heardFrom(camera, click.place, click.volume));
    for (const Sounding& horn : horns) {
        if (!isHeard(horn))
            continue;
        const std::string key = keyFor(horn);
        wav::Heard heard = heardFrom(camera, horn.place, horn.volume);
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
