#include "Showroom.hpp"

#include "Guard.hpp"
#include "Hook.hpp"
#include "game/Addresses.hpp"

namespace addon {
namespace {

void(__fastcall* g_showCar)(blur::Showroom*, void*, const blur::Car*, bool, int) = nullptr;

/// All cars share one file with the engines for the showroom, and each has a number in it. The game asks the car that stands there for its
/// number, a third of a second after the player has chosen another one. By then it has long loaded one of its own cars; but an add-on takes
/// longer, and then one heard the engine of the car before it. So the old one already gives the number of the new one.
void __fastcall onShowCar(blur::Showroom* showroom, void* unused, const blur::Car* car, bool isLocked, int paint)
{
    if (car != nullptr && showroom->carCount > 0 && showroom->first != nullptr)
        showroom->first->showroomEngine = car->showroomEngine;
    g_showCar(showroom, unused, car, isLocked, paint);
}

} // namespace

bool hookShowroom() { return hook(blur::address::kShowCar, &onShowCar, g_showCar); }

} // namespace addon
