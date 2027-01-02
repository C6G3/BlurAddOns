#include "Driver.hpp"

#include "Guard.hpp"
#include "Hook.hpp"
#include "Log.hpp"
#include "Math.hpp"
#include "PartNames.hpp"
#include "game/Addresses.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <mutex>
#include <numbers>
#include <optional>
#include <utility>

namespace addon {
namespace {

/// How a bone is turned against the one it hangs on.
struct Bone {
    float turn[4]; ///< a quaternion: x, y, z, w
    std::byte unknown10[0x20];
};
static_assert(sizeof(Bone) == 0x30);

/// All bones of a person.
struct Bones {
    struct Skeleton {
        std::byte unknown00[0x14];
        std::int16_t boneCount; // 14
    };
    const Skeleton* skeleton;
    Bone* list; // 04
};
static_assert(offsetof(Bones, list) == 4 && offsetof(Bones::Skeleton, boneCount) == 0x14);

struct Driver {
    std::byte unknown000[0x944];
    bool wantsToShift;       // 944  a movement of his right hand to the gear lever is due
    std::byte unknown945[0x3EF];
    const std::byte* pose;   // D34
    const addon::Frame* car; // D38  CarParts::frame of his car

    const Bones* bones() const { return reinterpret_cast<const Bones*>(pose + 0x64); }
};
static_assert(offsetof(Driver, wantsToShift) == 0x944 && offsetof(Driver, pose) == 0xD34 && offsetof(Driver, car) == 0xD38);

/// A hand, and from there the first and the last joint of its fingers. Each is the whole row of four; the thumb is the one between them.
enum BoneNumber : std::uint32_t { kLeftHand = 19, kRightHand = 25, kFingers = 1, kTips = 3, kAllBones = 32 };

constexpr float kLasts = 0.42f; ///< seconds for one pull: the hand reaches in, pulls, and closes around the steering wheel again

/// What a hand does besides holding the steering wheel. It is counted from there, so it stays right however far the wheel is turned.
struct Reach {
    float hand = 0;    ///< degrees towards the middle of the wheel
    float fingers = 0; ///< degrees, stretched
    float paddle = 0;  ///< how far the paddle has come with them: 0 to 1
};

struct Hand {
    float since = kLasts; ///< seconds since it has begun to pull
    Reach before, now;    ///< where it was then: the next gear can come while it still pulls

    void begin()
    {
        before = now;
        since = 0;
    }
    void goOn(float seconds);
};

/// A driver, and what his hands do.
struct Hands {
    ShiftStyle style = ShiftStyle::Stick;
    int gear = 0;
    Hand left, right;
};

std::mutex g_mutex; ///< the game may move several drivers at the same time
std::map<int, std::optional<ShiftStyle>> g_styles; ///< by the number of the car. Nothing: its 3D model says it
std::map<const addon::Frame*, Hands> g_hands;     ///< by the car that is drawn
std::map<const Bones*, std::pair<Reach, Reach>> g_pulling; ///< the drivers who pull in this picture: left, right
std::atomic<bool> g_isAnyPulling = false;
std::atomic<bool> g_isBroken = false;

void(__fastcall* g_tellDriver)(Driver*, void*, const void*) = nullptr;
void(__fastcall* g_placeBones)(void*, void*, Bones*, const void*) = nullptr;

/// 0 before a moment and 1 after another one, and in between slow at both ends.
float between(float time, float from, float to)
{
    const float share = std::clamp((time - from) / (to - from), 0.0f, 1.0f);
    return share * share * (3 - 2 * share);
}

/// The hand turns in and its fingers go behind the steering wheel, they pull the paddle, and everything goes back.
void Hand::goOn(float seconds)
{
    constexpr float kThere = 0.12f, kPulled = 0.22f, kLetsGo = 0.28f, kPaddleIsBack = 0.37f; // seconds
    constexpr float kReaching = 14, kPulling = 20, kStretched = 45, kBent = -6;               // degrees
    since = std::min(since + seconds, kLasts);
    const float out = between(since, 0, kThere), in = between(since, kThere, kPulled), back = between(since, kLetsGo, kLasts);
    now.hand = std::lerp(std::lerp(std::lerp(before.hand, kReaching, out), kPulling, in), 0.0f, back);
    now.fingers = std::lerp(std::lerp(std::lerp(before.fingers, kStretched, out), kBent, in), 0.0f, back);
    now.paddle = std::lerp(std::lerp(before.paddle, 0.0f, out), 1.0f, in) * (1 - between(since, kLetsGo, kPaddleIsBack));
}

/// How the driver shifts in a car that says nothing about it.
ShiftStyle usualIn(const blur::CarParts& car)
{
    constexpr int kPaddle = 20, kLeft = 5, kRight = 6;
    const bool hasLeft = partIn(car, {kPaddle, kLeft}) != nullptr, hasRight = partIn(car, {kPaddle, kRight}) != nullptr;
    return hasLeft && hasRight ? ShiftStyle::Paddles : hasRight ? ShiftStyle::RightPaddle : hasLeft ? ShiftStyle::LeftPaddle : ShiftStyle::Stick;
}

/// Around its own third axis, which goes through a hand from side to side.
void bend(Bone& bone, float degrees)
{
    const float half = degrees * std::numbers::pi_v<float> / 360, s = std::sin(half), c = std::cos(half);
    const auto [x, y, z, w] = bone.turn;
    const float turned[4] = {x * c + y * s, y * c - x * s, z * c + w * s, w * c - z * s};
    std::copy(std::begin(turned), std::end(turned), bone.turn);
}

/// `side`: 1 for the right hand, -1 for the left one, whose axes are mirrored.
void bend(Bone* hand, const Reach& reach, float side)
{
    bend(hand[0], side * reach.hand);
    bend(hand[kFingers], -side * reach.fingers);
    bend(hand[kTips], -side * reach.fingers);
}

/// The game tells a driver what his car does now. A new gear makes his hand go to the gear lever; with paddles it stays at the wheel.
void __fastcall onTellDriver(Driver* driver, void* unused, const void* car)
{
    g_tellDriver(driver, unused, car);
    const std::lock_guard lock(g_mutex); // (not in there: after a crash nobody would open it again)
    auto work = [driver] {
        g_pulling.erase(driver->bones());
        if (const auto hands = g_hands.find(driver->car); hands != g_hands.end() && hands->second.style != ShiftStyle::Stick) {
            driver->wantsToShift = false;
            const auto& [style, gear, left, right] = hands->second;
            if (left.since < kLasts || right.since < kLasts)
                g_pulling[driver->bones()] = {left.now, right.now};
        }
        g_isAnyPulling = !g_pulling.empty();
    };
    if (Crash crash; !g_isBroken && !runGuarded(work, crash)) {
        g_isBroken = true;
        failure("The hands of the drivers went wrong ({}). They go to the gear lever until the next start.", crash.describe());
    }
}

/// The pose of a person is complete, and from it the game works out where each of the bones is. It does so in several threads, for everybody on the track.
void __fastcall onPlaceBones(void* places, void* unused, Bones* bones, const void* skeleton)
{
    if (g_isAnyPulling && !g_isBroken) {
        std::optional<std::pair<Reach, Reach>> pulling;
        {
            const std::lock_guard lock(g_mutex);
            if (const auto found = g_pulling.find(bones); found != g_pulling.end())
                pulling = found->second;
        }
        auto work = [bones, &pulling] {
            if (!pulling || bones->skeleton == nullptr || bones->list == nullptr || bones->skeleton->boneCount != kAllBones)
                return;
            bend(bones->list + kLeftHand, pulling->first, -1);
            bend(bones->list + kRightHand, pulling->second, 1);
        };
        if (Crash crash; !runGuarded(work, crash))
            g_isBroken = true;
    }
    g_placeBones(places, unused, bones, skeleton);
}

} // namespace

void rememberDriver(int car, std::optional<ShiftStyle> style)
{
    const std::lock_guard lock(g_mutex);
    g_styles[car] = style;
}

Pull shiftOf(const blur::Vehicle& vehicle, float seconds)
{
    const blur::CarParts& car = *blur::partsOf(vehicle);
    const std::lock_guard lock(g_mutex);
    const auto style = g_styles.find(vehicle.number);
    const auto [found, isNew] = g_hands.try_emplace(&car.frame);
    Hands& hands = found->second;
    hands.style = style != g_styles.end() && style->second ? *style->second : usualIn(car);
    const int before = std::exchange(hands.gear, car.gear);
    if (!isNew && car.gear != before && hands.style != ShiftStyle::Stick) {
        const bool isUp = car.gear > before;
        const bool isRight = hands.style == ShiftStyle::RightPaddle || (hands.style == ShiftStyle::Paddles && isUp) || (hands.style == ShiftStyle::PaddlesReversed && !isUp);
        (isRight ? hands.right : hands.left).begin();
    }
    hands.left.goOn(seconds);
    hands.right.goOn(seconds);
    return {hands.left.now.paddle, hands.right.now.paddle};
}

void forgetDrivers()
{
    const std::lock_guard lock(g_mutex);
    g_hands.clear();
    g_pulling.clear();
    g_isAnyPulling = false;
}

bool hookDriver() { return hook(blur::address::kTellDriver, &onTellDriver, g_tellDriver) && hook(blur::address::kPlaceBones, &onPlaceBones, g_placeBones); }

} // namespace addon
