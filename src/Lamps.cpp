#include "Lamps.hpp"

#include "Hook.hpp"
#include "game/Lamps.hpp"

#include <cstdint>

namespace addon {
namespace {

void(__fastcall* g_flicker)(blur::DamagedLamp*, void*, std::uint32_t, float) = nullptr;

/// Once per picture and lamp, as long as it is damaged. Before it begins to flicker the game remembers how bright the lamp is, to give it that
/// back in the end; but the number it remembers is how bright this lamp gets when it is on.
void __fastcall onFlicker(blur::DamagedLamp* lamp, void* unused, std::uint32_t unknown, float seconds)
{
    const bool wasFlickering = lamp->isFlickering;
    g_flicker(lamp, unused, unknown, seconds);
    blur::LampPart* part = lamp->part;
    if (!wasFlickering || lamp->isFlickering || part == nullptr || part->lamp == nullptr || part->lamp->kind != blur::Lamp::kLamp)
        return;
    // Only now, because somebody may have braked in the meantime.
    if (const auto lit = blur::howFarIsOn(*part))
        part->lamp->lit = *lit;
}

} // namespace

bool hookLamps() { return hook(blur::address::kFlicker, &onFlicker, g_flicker); }

} // namespace addon
