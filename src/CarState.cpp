#include "CarState.hpp"

#include "Math.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace addon {
namespace {

std::uint32_t g_most = 0; ///< points that the car had at the beginning of the race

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

float share(float part, float whole) { return std::abs(whole) > 1e-6f ? part / whole : 0; }

/// How far a wheel may spin until the game steps in, the way the game works it out.
float mostSpinOf(const blur::Turning& wheel, const blur::Body& body, const blur::Handling& handling, const blur::Tyres& tyres)
{
    constexpr float kMilesPerHour = 0.447f; // in metres per second
    const float beyond = std::max(std::abs(share(wheel.slipSideways, tyres.sideways)) - 1, 0.0f), sideways = std::min(share(beyond * beyond, handling.mostSideways * handling.mostSideways), 1.0f);
    const float until = handling.untilSpeed * kMilesPerHour, slow = (until - length(body.velocity)) * blur::memoryAt<const float>(blur::address::kSpinWhenSlow) / (until + 1);
    return std::min(handling.mostSpin * std::sqrt(1 - sideways) * std::max(slow, 1.0f), body.mostSpin);
}

} // namespace

Aids aidsOf(const blur::Vehicle& vehicle, float seconds)
{
    constexpr int kWheels = 4;
    constexpr float kPressed = 0.05f;                   // of a pedal
    constexpr float kFastEnough = 6, kSideways = 0.12f; // metres per second, and radians: seven degrees
    static Lasting s_spinning, s_sliding, s_locking;

    const blur::CarParts& car = *blur::partsOf(vehicle);
    bool isSpinning = false, isLocking = false;
    for (int i = 0; vehicle.wheels != nullptr && i < kWheels; ++i) {
        const blur::Turning* const wheel = vehicle.wheels[i].turning;
        const blur::Body* const body = wheel != nullptr && wheel->isOnTheGround ? wheel->body : nullptr;
        const blur::Handling* const handling = body != nullptr ? body->handling : nullptr;
        if (handling == nullptr)
            continue;
        const blur::Tyres& tyres = handling->axles[wheel->number > 1 ? 1 : 0];
        const float slower = share(wheel->slipAlong, tyres.along);
        isLocking = isLocking || (body->hasAntiLock && slower > 1);
        isSpinning = isSpinning || (body->hasTractionControl && wheel->isDriven && -slower > mostSpinOf(*wheel, *body, *handling, tyres));
    }
    const float ahead = dot(car.velocity, car.frame.forward), aside = dot(car.velocity, car.frame.right);
    return {.isSpinning = s_spinning.update(isSpinning && car.throttle > kPressed, seconds),
            .isLocking = s_locking.update(isLocking && car.brake > kPressed, seconds),
            .isSliding = s_sliding.update(car.isOnTheGround && ahead > kFastEnough && std::abs(aside) > ahead * kSideways, seconds)};
}

float healthOf(const blur::Vehicle& vehicle)
{
    g_most = std::max(g_most, vehicle.health);
    return g_most > 0 ? static_cast<float>(vehicle.health) / static_cast<float>(g_most) : 1;
}

int smokeOf(const blur::Vehicle& vehicle) { return vehicle.thickSmoke != 0 ? 2 : vehicle.thinSmoke != 0 ? 1 : 0; }

void forgetHealth() { g_most = 0; }

} // namespace addon
