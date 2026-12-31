#pragma once
// The car the first player is in, and from where he sees it: only what Lights.cpp needs.

#include "Math.hpp"
#include "game/Addresses.hpp"

#include <cstddef>
#include <cstdint>

namespace blur {

struct Camera {
    std::byte unknown00[0x2C];
    addon::Vec3 position; // 2C
    std::byte unknown38[0x10];
    float turn[4];        // 48  how it stands: a quaternion, x, y, z, w

    addon::Frame frame() const
    {
        const auto [x, y, z, w] = turn;
        return {{1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)},
                {2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)},
                {2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)},
                position};
    }
};
static_assert(offsetof(Camera, position) == 0x2C && offsetof(Camera, turn) == 0x48);

/// The cameras of one player on his car.
struct Feed {
    std::byte unknown00[0x2C];
    std::uint32_t vehicle; // 2C  the number behind which the car is
    const Camera* shown;   // 30  what comes out
};
static_assert(offsetof(Feed, vehicle) == 0x2C && offsetof(Feed, shown) == 0x30);

struct Player {
    std::byte unknown00[8];
    const Feed* feed; // 08
};

struct Cameras {
    std::byte unknown00[0x1C];
    const Player* players; // 1C
    std::byte unknown20[4];
    int playerCount;       // 24
};
static_assert(offsetof(Cameras, players) == 0x1C && offsetof(Cameras, playerCount) == 0x24);

/// The first player's cameras, or null while there is no race.
inline const Feed* firstFeed()
{
    const auto* cameras = reinterpret_cast<const Cameras*(__cdecl*)()>(address::kCamerasOfRace)();
    return cameras != nullptr && cameras->players != nullptr && cameras->playerCount > 0 ? cameras->players[0].feed : nullptr;
}

/// The car they are at, or null.
inline const Vehicle* vehicleOf(const Feed& feed) { return reinterpret_cast<const Vehicle*(__cdecl*)(const std::uint32_t*)>(address::kVehicleOf)(&feed.vehicle); }

} // namespace blur
