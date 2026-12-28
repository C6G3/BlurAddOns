#include "Menus.hpp"

#include "AddOns.hpp"
#include "Log.hpp"
#include "LuaGuard.hpp"
#include "game/Addresses.hpp"
#include "game/Network.hpp"

#include <cstring>
#include <iterator>
#include <utility>

namespace addon {
namespace {

constexpr const char* kRegistryName = "BlurAddOns"; ///< where the script's function for every frame is kept

// What addon_cars.lua gets as "host" ----------------------------------------------------------------

/// addon_cars([all]) -> { { id = number, pack = name of the add-on }, ... }. Without `all`, only those that belong to
/// this PC, not those of other players.
int __cdecl addOnCars(lua::State* L)
{
    const bool all = lua::toboolean(L, 1) != 0;
    lua::createtable(L, 0, 0);
    int count = 0;
    for (const AddOn& addOn : addOns()) {
        if (addOn.received && !all)
            continue;
        for (const int car : addOn.cars) {
            lua::createtable(L, 0, 2);
            lua::pushinteger(L, car);
            lua::setfield(L, -2, "id");
            lua::pushstring(L, addOn.name.c_str());
            lua::setfield(L, -2, "pack");
            lua::rawseti(L, -2, ++count);
        }
    }
    return 1;
}

int __cdecl online(lua::State* L)
{
    lua::pushboolean(L, blur::isOnline());
    return 1;
}

int __cdecl warn(lua::State* L)
{
    warning("{}", lua::checklstring(L, 1, nullptr));
    return 0;
}

/// One of the pieces a menu consists of, by its number, or null.
char* gadget(lua::State* L, int argument = 1)
{
    const auto number = static_cast<unsigned>(lua::checknumber(L, argument));
    return reinterpret_cast<char*(__stdcall*)(unsigned)>(blur::address::kFindGadget)(number);
}

/// What is on a higher layer is drawn later. The game has functions that change it, but none that tells it.
int __cdecl gadgetLayer(lua::State* L)
{
    const char* found = gadget(L);
    if (found == nullptr)
        return 0;
    lua::pushinteger(L, *reinterpret_cast<const int*>(found + blur::address::kGadgetLayerOffset));
    return 1;
}

/// Takes everything out of a shape (UIEnums.ButtonTypes.STATIC_SHAPE) until it gets another name.
int __cdecl clearShape(lua::State* L)
{
    if (char* found = gadget(L))
        *reinterpret_cast<int*>(found + blur::address::kShapeLengthOffset) = 0;
    return 0;
}

/// is_outline(name of a picture)
int __cdecl isOutlinePicture(lua::State* L)
{
    lua::pushboolean(L, isOutline(lua::checklstring(L, 1, nullptr)));
    return 1;
}

/// same_colours(gadget, other): gives the other one the colours of the first. The game can only change them, not tell them.
int __cdecl sameColours(lua::State* L)
{
    const char* from = gadget(L);
    char* to = gadget(L, 2);
    if (from != nullptr && to != nullptr)
        std::memcpy(to + blur::address::kGadgetColoursOffset, from + blur::address::kGadgetColoursOffset, blur::address::kGadgetColoursSize);
    return 0;
}

void pushHost(lua::State* L, bool anyEvent)
{
    constexpr std::pair<const char*, lua::CFunction> kFunctions[] = {
        {"addon_cars", addOnCars}, {"clear_shape", clearShape}, {"gadget_layer", gadgetLayer}, {"guard", guardNative},
        {"is_outline", isOutlinePicture}, {"online", online}, {"same_colours", sameColours}, {"warn", warn}};
    lua::createtable(L, 0, static_cast<int>(std::size(kFunctions)) + 1);
    for (const auto& [name, function] : kFunctions) {
        lua::pushcclosure(L, function, 0);
        lua::setfield(L, -2, name);
    }
    lua::pushboolean(L, anyEvent);
    lua::setfield(L, -2, "any_event");
}

} // namespace

void Menus::start(lua::State* L)
{
    m_running = L;
    lua::checkstack(L, 32);
    if (lua::loadbuffer(L, m_script.data(), m_script.size(), "=addon_cars") != 0) {
        failure("The script for the menus can't be read: {}", lua::tostring(L, -1));
        lua::pop(L, 1);
        m_failed = true;
        return;
    }
    pushHost(L, m_anyEvent);
    m_failed = !callGuarded(L, 1, 1, "putting add-on cars into the menus");
    if (!m_failed)
        lua::setfield(L, lua::kRegistry, kRegistryName);
}

void Menus::onFrame(lua::State* L)
{
    if (L == nullptr)
        return;
    if (L != m_running) // the game has started its scripts, for the first time or again
        start(L);
    if (m_failed)
        return;
    lua::getfield(L, lua::kRegistry, kRegistryName);
    m_failed = !callGuarded(L, 0, 0, "showing pictures of add-on cars");
}

} // namespace addon
