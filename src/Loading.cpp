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
void __fastcall onUpdateWorld(void* world, void* unused)
{
    const blur::Mode* mode = currentMode();
    const bool wasToTell = mode != nullptr && mode->tellsMenus && mode->kind != blur::Mode::kRace;
    g_updateWorld(world, unused);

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

} // namespace

bool hookLoading() { return hook(blur::address::kUpdateWorld, &onUpdateWorld, g_updateWorld); }

} // namespace addon
