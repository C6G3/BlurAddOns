#include "Showroom.hpp"

#include "AddOns.hpp"
#include "Guard.hpp"
#include "Hook.hpp"
#include "Log.hpp"
#include "LuaGuard.hpp"
#include "WavSounds.hpp"
#include "game/Addresses.hpp"

#include <algorithm>
#include <chrono>
#include <exception>
#include <optional>
#include <string>
#include <vector>

namespace addon {
namespace {

using Clock = std::chrono::steady_clock;

constexpr const char* kOwnSound = "audio\\showroom.wav";
constexpr float kNoEngine = 1000;                           ///< none of the game's engines has this number, so none is heard
constexpr auto kDelay = std::chrono::milliseconds(760);     ///< after the player has chosen a car: the game's engines come after the whoosh of the menu, too

wav::Player g_sounds([](const std::string& problem) { warning("The showroom: {}", problem); });
int g_car = 0;                                  ///< the one that stands there, or 0
std::optional<std::vector<char>> g_ownSound;    ///< ... and its sound, if it brings one
std::optional<Clock::time_point> g_due;         ///< when that begins

void(__fastcall* g_showCar)(blur::Showroom*, void*, const blur::Car*, bool, int) = nullptr;
bool(__fastcall* g_menuSound)(blur::MenuSounds*, void*, const blur::MenuSound*) = nullptr;

std::optional<std::vector<char>> ownSoundOf(int car)
{
    try {
        std::optional<std::vector<char>> file = fileOf(car, kOwnSound);
        if (file && !wav::waveFrom(*file)) {
            warning("{} is no .wav file with 8 or 16 bits, so the car is heard with an engine of the game.", kOwnSound);
            return std::nullopt;
        }
        return file;
    } catch (const std::exception& error) {
        warning("{} can't be read: {}.", kOwnSound, error.what());
        return std::nullopt;
    }
}

/// The game's own recordings are in one file, and each car has a number in it. The game asks the car that stands there for its
/// number, a third of a second after the player has chosen another one. By then it has long loaded one of its own cars; but an add-on takes
/// longer, and then one heard the engine of the car before it. So the old one already gives the number of the new one.
void __fastcall onShowCar(blur::Showroom* showroom, void* unused, blur::Car* car, bool isLocked, int paint)
{
    const int number = car != nullptr ? car->number : 0;
    if (number != g_car) {
        g_car = number;
        g_ownSound = number != 0 ? ownSoundOf(number) : std::nullopt;
    }
    if (g_ownSound)
        car->showroomEngine = kNoEngine; // the car that is being loaded takes it from here
    if (car != nullptr && showroom->carCount > 0 && showroom->first != nullptr)
        showroom->first->showroomEngine = car->showroomEngine;
    g_showCar(showroom, unused, car, isLocked, paint);
}

/// The menus play a sound.
bool __fastcall onMenuSound(blur::MenuSounds* sounds, void* unused, const blur::MenuSound* sound)
{
    const bool isSound = sound->kind == blur::MenuSound::kPlay;
    const bool isNewCar = isSound && sound->which == blur::MenuSound::kNewCar && sounds->isInShowroom;
    if (isNewCar || (isSound && (sound->which == blur::MenuSound::kNewLockedCar || sound->which == blur::MenuSound::kLeavesShowroom))) {
        g_sounds.fade();
        g_due = isNewCar ? std::optional(Clock::now() + kDelay) : std::nullopt;
    }
    return g_menuSound(sounds, unused, sound);
}

/// How loud the player wants the sounds of the game, 0 to 1. In its options there are 9 steps, and it takes the square of them.
float volumeOfSounds(lua::State* L)
{
    constexpr float kSteps = 9, kUsual = 7;
    const int before = lua::gettop(L);
    double chosen = kUsual;
    lua::checkstack(L, 8);
    lua::getfield(L, lua::kGlobals, "Amax");
    if (lua::type(L, -1) == lua::Type::Table) {
        lua::getfield(L, -1, "Options");
        if (lua::type(L, -1) == lua::Type::Function && callGuarded(L, 0, 1, "asking for the volume") && lua::type(L, -1) == lua::Type::Table) {
            lua::getfield(L, -1, "fx_vol");
            if (lua::isnumber(L, -1) != 0)
                chosen = lua::tonumber(L, -1);
        }
    }
    lua::settop(L, before);
    const float share = std::clamp(static_cast<float>(chosen) / kSteps, 0.0f, 1.0f);
    return share * share;
}

} // namespace

bool hookShowroom()
{
    return hook(blur::address::kShowCar, reinterpret_cast<void(__fastcall*)(blur::Showroom*, void*, const blur::Car*, bool, int)>(&onShowCar), g_showCar)
        && hook(blur::address::kMenuSound, &onMenuSound, g_menuSound);
}

void updateShowroom(lua::State* L)
{
    g_sounds.update();
    if (!g_due || Clock::now() < *g_due)
        return;
    g_due.reset();
    if (!g_ownSound || L == nullptr)
        return;
    g_sounds.forget(kOwnSound); // that was another car's
    g_sounds.add(kOwnSound, *g_ownSound);
    g_sounds.play(kOwnSound, {.volume = volumeOfSounds(L)});
}

} // namespace addon
