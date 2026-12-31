#include "CarState.hpp"

#include "Hook.hpp"
#include "game/Addresses.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>

namespace addon {
namespace {

constexpr int kHealth = 0; ///< what the screen hears about: how many points are left
std::atomic<int> g_points = 0, g_all = 0; ///< a car begins a race with all of them

int(__fastcall* g_tellScreen)(void*, void*, int, int, const int*) = nullptr;

int __fastcall onTellScreen(void* screen, void* unused, int what, int player, const int* number)
{
    if (what == kHealth && player == 0 && number != nullptr) {
        g_points = std::max(*number, 0);
        g_all = std::max(g_all.load(), g_points.load());
    }
    return g_tellScreen(screen, unused, what, player, number);
}

/// How big a wheel is on the road. The tyre's box around it says it.
float radiusOf(const blur::CarParts& car)
{
    constexpr int kTyre = 2, kUsualPlace = 1;
    constexpr float kUsual = 0.35f;
    const blur::Part& tyre = car.parts[kTyre].places[kUsualPlace];
    if (tyre.element == nullptr)
        return kUsual;
    const float radius = (tyre.element->high.y - tyre.element->low.y) / 2;
    return radius > 0.15f && radius < 1 ? radius : kUsual;
}

/// Real ones, too, stay on for a moment. Otherwise nobody could see them.
class Lasting {
public:
    bool update(bool isNow, float seconds)
    {
        constexpr float kStays = 0.25f;
        m_left = isNow ? kStays : std::max(m_left - seconds, 0.0f);
        return m_left > 0;
    }

private:
    float m_left = 0;
};

} // namespace

Aids aidsOf(const blur::Vehicle& vehicle, float seconds)
{
    constexpr int kWheels = 4;
    constexpr float kSlowest = 1.5f;             // metres per second: below that, every wheel seems to slip
    constexpr float kSpins = 1.2f, kLocks = 0.92f; // times as fast as the road passes by
    constexpr float kPressed = 0.3f;             // of a pedal
    constexpr float kFastEnough = 6, kSideways = 0.12f; // metres per second, and radians: seven degrees
    static Lasting s_spinning, s_sliding, s_locking;

    const blur::CarParts& car = *blur::partsOf(vehicle);
    const float ahead = dot(car.velocity, car.frame.forward), aside = dot(car.velocity, car.frame.right);
    float fastest = 1, slowest = 1;
    if (vehicle.wheels != nullptr && std::abs(ahead) > kSlowest && car.isOnTheGround) {
        const float radius = radiusOf(car);
        for (int i = 0; i < kWheels; ++i) {
            const blur::Turning* const wheel = vehicle.wheels[i].turning;
            const float share = wheel != nullptr ? wheel->speed * radius / ahead : 1;
            if (!std::isfinite(share))
                continue;
            fastest = std::max(fastest, share);
            slowest = std::min(slowest, share);
        }
    }
    Aids aids;
    aids.isSpinning = s_spinning.update(car.throttle > kPressed && fastest > kSpins, seconds);
    aids.isLocking = s_locking.update(car.brake > kPressed && slowest < kLocks, seconds);
    aids.isSliding = s_sliding.update(car.isOnTheGround && ahead > kFastEnough && std::abs(aside) > ahead * kSideways, seconds);
    return aids;
}

float healthOfOwnCar()
{
    const int all = g_all;
    return all > 0 ? static_cast<float>(g_points) / static_cast<float>(all) : 1;
}

void forgetHealth() { g_points = g_all = 0; }

bool hookCarState() { return hook(blur::address::kTellScreen, &onTellScreen, g_tellScreen); }

} // namespace addon
