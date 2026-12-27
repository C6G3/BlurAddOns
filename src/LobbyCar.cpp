#include "LobbyCar.hpp"

#include "AddOns.hpp"
#include "Hook.hpp"
#include "game/Addresses.hpp"
#include "game/Network.hpp"

#include <algorithm>
#include <iterator>

namespace addon {
namespace {

void(__fastcall* g_pickCar)(void* rules, void*, int pad, blur::CarChoice*, bool) = nullptr;

bool isOurs(int car)
{
    return std::ranges::any_of(addOns(), [car](const AddOn& one) { return !one.received && std::ranges::find(one.cars, car) != one.cars.end(); });
}

/// Whether the rules of this race let him drive it: its class, above all.
bool isAllowed(int car)
{
    void* const race = blur::memoryAt<void*>(blur::address::kNetworkRace);
    return race != nullptr && reinterpret_cast<bool(__thiscall*)(void*, int)>(blur::address::kIsCarAllowed)(race, car);
}

/// The game remembers which car the player had last, and which one in each class, but it looks for it in its own list of cars. An add-on isn't
/// in there, and so after every race the player had any other car. Here he gets his own one back.
void __fastcall onPickCar(void* rules, void* unused, int pad, blur::CarChoice* choice, bool more)
{
    blur::Profile* const profile = reinterpret_cast<blur::Profile*(__thiscall*)(std::uintptr_t)>(blur::address::kProfileOf)(blur::address::kProfiles);
    const blur::LastCars last = profile != nullptr ? profile->last : blur::LastCars{}; // the game puts its choice there
    g_pickCar(rules, unused, pad, choice, more);
    const blur::Car* picked = blur::findCar(choice->car);
    if (profile == nullptr || picked == nullptr || blur::isOnline())
        return;
    const bool hasClass = picked->carClass >= 0 && picked->carClass < static_cast<int>(std::size(last.ofClass));
    for (const int car : {last.car, hasClass ? last.ofClass[picked->carClass] : 0}) {
        if (car == 0 || !isAllowed(car))
            continue;
        if (const blur::Car* own = isOurs(car) ? blur::findCar(car) : nullptr) {
            choice->car = car;
            choice->paint = reinterpret_cast<std::uint32_t(__thiscall*)(blur::Profile*, int, bool)>(blur::address::kPaintOf)(profile, car, true);
            choice->content = static_cast<std::uint16_t>((choice->content & 0x8000) | own->content);
            reinterpret_cast<void(__thiscall*)(blur::Profile*, int)>(blur::address::kRememberCar)(profile, car);
        }
        return; // the game has found all others itself
    }
}

} // namespace

bool hookLobbyCar() { return hook(blur::address::kPickCar, &onPickCar, g_pickCar); }

} // namespace addon
