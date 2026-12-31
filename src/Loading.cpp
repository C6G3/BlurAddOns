#include "Loading.hpp"

#include "Hook.hpp"
#include "Log.hpp"
#include "game/Addresses.hpp"

namespace addon {
namespace {

void(__fastcall* g_updateWorld)(void* world, void*) = nullptr;
const blur::Scene* g_owed = nullptr; ///< the loading screen still has to hear that this one is there

const blur::Mode* currentMode()
{
    const auto* game = blur::memoryAt<const char*>(blur::address::kGame);
    return game != nullptr ? *reinterpret_cast<const blur::Mode* const*>(game + blur::address::kModeOffset) : nullptr;
}

/// The loading screen waits for the scenery behind the menus, and for the car that stands in it. When the scenery is there, the game looks
/// whether the car is, too, and says "ready". If it isn't, the game says nothing, and it never looks again: whenever the disk is quick, or
/// this moment comes late, the loading screen waits forever. So then it hears it from here, as soon as the car is there.
///
/// When the scenery of a race is there, the game shows it. But if the one behind the menus never got ready, because the player was quicker, the note that
/// the menus have to hear of it is still there. Then the game only takes that away: there is a race without a picture, and its display runs.
void __fastcall onUpdateWorld(void* world, void* unused)
{
    const auto* const scenery = static_cast<const blur::World*>(world);
    const blur::Mode* mode = currentMode();
    const bool isNoteThere = mode != nullptr && mode->tellsMenus;
    const bool wasToTell = isNoteThere && mode->kind != blur::Mode::kRace;
    const bool wasToShow = isNoteThere && mode->kind == blur::Mode::kRace && !scenery->isReady;
    g_updateWorld(world, unused);

    if (wasToShow && scenery->isReady) {
        reinterpret_cast<void(__thiscall*)(void*)>(blur::address::kShowWorld)(blur::memoryAt<void*>(blur::address::kGame));
        info("The race is shown now. The game had forgotten it.");
    }
    mode = currentMode();
    const blur::Scene* scene = mode != nullptr && mode->kind != blur::Mode::kRace ? mode->scene : nullptr;
    if (wasToTell && scene != nullptr && !mode->tellsMenus)
        g_owed = scene->hasCars ? nullptr : scene;
    if (g_owed != scene)
        g_owed = nullptr;
    if (g_owed == nullptr || !scene->hasCars || scene->stage != blur::Scene::kRuns)
        return;
    g_owed = nullptr;
    const blur::MenuMessage message{blur::MenuMessage::kSceneReady, sizeof(message), {}};
    reinterpret_cast<void(__thiscall*)(void*, const blur::MenuMessage*, int)>(blur::address::kTellMenus)(reinterpret_cast<void*>(blur::address::kMenuPost), &message, -1);
    info("The car behind the menus came after everything else. The loading screen was told that all is there.");
}

int(__fastcall* g_unloadWorld)(void* world, void*) = nullptr;

/// When all files of a world are there, the game holds up the thread that loads them, for as long as the graphics card needs to get everything. That takes
/// some pictures. If the world goes in this time, because the player starts a race just then, the game forgets to let the thread go on: the race
/// waits for its first file, and the loading screen stays forever.
int __fastcall onUnloadWorld(void* world, void* unused)
{
    const auto* const going = static_cast<const blur::World*>(world);
    void* const loader = blur::memoryAt<void*>(blur::address::kLoader);
    if (going->holdsLoader && !going->hasLetItGo && loader != nullptr) {
        reinterpret_cast<bool(__thiscall*)(void*)>(blur::address::kLetLoaderGo)(loader);
        info("The scenery had to go before it was ready. The game can load the next one.");
    }
    return g_unloadWorld(world, unused);
}

} // namespace

bool hookLoading() { return hook(blur::address::kUpdateWorld, &onUpdateWorld, g_updateWorld) && hook(blur::address::kUnloadWorld, &onUnloadWorld, g_unloadWorld); }

} // namespace addon
