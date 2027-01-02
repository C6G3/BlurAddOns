#include "Electrics.hpp"

#include "CarLights.hpp"
#include "CarState.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <mutex>
#include <numbers>
#include <utility>

namespace addon {
namespace {

constexpr std::size_t kMostNames = 4096, kLongestName = 200;

struct Entry {
    Value value;               ///< nothing: it is gone
    std::uint32_t version = 0; ///< when it changed last
    bool isOfGame = false;     ///< nobody else writes it
};

struct Switched {
    std::string_view name, what; ///< in the table, and for switchInCar()
};
constexpr Switched kSwitches[] = {{"signal_left", "left"},      {"signal_right", "right"},    {"hazard", "hazard"},
                                  {"headlights", "headlights"}, {"fog_lights", "fog lights"}, {"underglow", "underglow"},
                                  {"siren", "siren"},           {"horn", "horn"},
                                  {"taillights", "taillights"}, {"high_beams", "high beams"},
                                  {"high_beam_flash", "flash"}};
constexpr std::string_view kSirenSound = "siren_sound"; ///< a number: 0 is silent, and its sounds begin with 1

std::mutex g_mutex;
std::map<std::string, Entry, std::less<>> g_entries;
std::uint32_t g_version = 1;
std::map<int, Value::Table> g_first; ///< by the number of the car
int g_car = 0;
Vec3 g_velocity, g_acceleration;
float g_seconds = 0;

// All with the mutex.

void put(std::string_view name, Value value, bool isOfGame)
{
    auto entry = g_entries.find(name);
    if (entry == g_entries.end())
        entry = g_entries.emplace(std::string(name), Entry{}).first;
    entry->second.isOfGame = isOfGame;
    if (entry->second.version != 0 && entry->second.value == value)
        return;
    entry->second.value = std::move(value);
    entry->second.version = ++g_version;
}

void beginAnew(int car)
{
    for (auto& [name, entry] : g_entries)
        put(name, {}, false);
    g_car = car;
    g_acceleration = {};
    g_seconds = 0;
    if (const auto first = g_first.find(car); first != g_first.end())
        for (const auto& [name, value] : first->second)
            put(name, value, false);
}

/// How far the driver's hands have turned the steering wheel, in degrees.
float handsOf(const blur::CarParts& car)
{
    struct Driver {
        std::byte unknown000[0xD38];
        const Frame* car;
        std::byte unknownD3C[0x54];
        float turned; // D90
    };
    static_assert(offsetof(Driver, car) == 0xD38 && offsetof(Driver, turned) == 0xD90);
    struct Drivers {
        std::byte unknown00[0x10];
        const Driver* const* list;
        std::byte unknown14[4];
        std::uint32_t count; // 18
    };
    static_assert(offsetof(Drivers, count) == 0x18);
    const auto* const drivers = blur::memoryAt<const Drivers*>(blur::address::kDrivers);
    for (std::uint32_t i = 0; drivers != nullptr && drivers->list != nullptr && i < std::min(drivers->count, 64u); ++i)
        if (const Driver* const driver = drivers->list[i]; driver != nullptr && driver->car == &car.frame)
            return std::isfinite(driver->turned) ? driver->turned * 180 / std::numbers::pi_v<float> : 0;
    return 0;
}

/// The physics move in steps, so from one picture to the next the speed jumps or stands still. A fifth of a second evens that out.
void feelPush(const blur::CarParts& car, float seconds)
{
    constexpr float kGravity = 9.81f, kSettles = 0.2f;
    if (seconds <= 0)
        return;
    const Vec3 change = (car.velocity - g_velocity) * (1 / (seconds * kGravity));
    const Vec3 pushed{dot(change, car.frame.right), dot(change, car.frame.up), dot(change, car.frame.forward)};
    g_acceleration = g_seconds > 0 ? g_acceleration + (pushed - g_acceleration) * (1 - std::exp(-seconds / kSettles)) : Vec3{};
    g_velocity = car.velocity;
    g_seconds += seconds;
}

/// So few digits that a number that stands still really does.
double rounded(float value, double steps = 10000) { return std::isfinite(value) ? std::round(value * steps) / steps + 0.0 : 0; } // never -0

} // namespace

std::optional<Value> electric(std::string_view name)
{
    const std::lock_guard lock(g_mutex);
    if (const auto entry = g_entries.find(name); entry != g_entries.end())
        return entry->second.value.isNothing() ? std::nullopt : std::optional(entry->second.value);
    const std::size_t dot = name.find('.');
    const auto entry = g_entries.find(name.substr(0, dot));
    if (dot == std::string_view::npos || entry == g_entries.end())
        return std::nullopt;
    const Value* value = &entry->second.value;
    for (std::string_view rest = name.substr(dot + 1); value != nullptr && !rest.empty();) {
        const std::size_t end = std::min(rest.find('.'), rest.size());
        value = value->at(rest.substr(0, end));
        rest.remove_prefix(std::min(end + 1, rest.size()));
    }
    return value != nullptr && !value->isNothing() ? std::optional(*value) : std::nullopt;
}

Wrote setElectric(std::string_view name, Value value)
{
    if (const auto* const of = std::ranges::find(kSwitches, name, &Switched::name); of != std::end(kSwitches)) {
        const int isOn = switchInCar(of->what, value.isOn() ? Switch::On : Switch::Off);
        const std::lock_guard lock(g_mutex);
        if (isOn >= 0)
            put(name, isOn == 1, false);
        return isOn >= 0 ? Wrote::Yes : Wrote::ReadOnly;
    }
    if (name == kSirenSound) {
        const std::optional<double> number = value.number();
        const std::optional<int> chosen = number ? soundOfSiren(static_cast<int>(std::clamp(*number, 0.0, 100.0))) : std::nullopt;
        const std::lock_guard lock(g_mutex);
        if (chosen)
            put(name, *chosen, false);
        return chosen ? Wrote::Yes : Wrote::ReadOnly;
    }
    const std::lock_guard lock(g_mutex);
    const std::string_view first = g_entries.contains(name) ? name : name.substr(0, name.find('.'));
    const auto entry = g_entries.find(first);
    if (entry != g_entries.end() && entry->second.isOfGame)
        return Wrote::ReadOnly;
    if (first.empty() || name.size() > kLongestName || (entry == g_entries.end() && g_entries.size() >= kMostNames))
        return Wrote::NoRoom;
    if (first.size() == name.size()) {
        put(name, std::move(value), false);
        return Wrote::Yes;
    }
    // Into a table: a new one takes the place of the old one, so everybody hears of it.
    Value whole = entry != g_entries.end() ? entry->second.value : Value{};
    Value* at = &whole;
    for (std::string_view rest = name.substr(first.size() + 1);;) {
        const std::size_t end = std::min(rest.find('.'), rest.size());
        const std::string_view step = rest.substr(0, end);
        const bool isLast = end == rest.size();
        Value* next = at->at(step);
        if (next == nullptr) {
            if (at->as<Value::Table>() == nullptr)
                *at = Value::Table{};
            next = &at->as<Value::Table>()->emplace_back(std::string(step), Value{}).second;
        }
        if (isLast) {
            *next = std::move(value);
            break;
        }
        at = next;
        rest.remove_prefix(end + 1);
    }
    put(first, std::move(whole), false);
    return Wrote::Yes;
}

Value electricsSince(std::uint32_t& version)
{
    const std::lock_guard lock(g_mutex);
    Value::Table news;
    for (const auto& [name, entry] : g_entries)
        if (entry.version > version && !(version == 0 && entry.value.isNothing()))
            news.emplace_back(name, entry.value);
    version = g_version;
    return news;
}

void rememberElectrics(int car, Value::Table first)
{
    const std::lock_guard lock(g_mutex);
    g_first[car] = std::move(first);
}

void updateElectrics(const blur::Vehicle* vehicle, Pull pull, float seconds)
{
    const blur::CarParts* const car = vehicle != nullptr ? blur::partsOf(*vehicle) : nullptr;
    std::pair<std::string_view, bool> switched[std::size(kSwitches)];
    if (car != nullptr)
        for (std::size_t i = 0; i < std::size(kSwitches); ++i)
            switched[i] = {kSwitches[i].name, switchInCar(kSwitches[i].what, Switch::Ask) == 1};
    const Blink blink = ownBlink();
    Value::List siren;
    for (const bool isLit : ownSirenLamps())
        siren.emplace_back(isLit);
    auto dials = car != nullptr ? ownDials() : std::vector<std::pair<std::string, Value>>{};
    const std::optional<int> soundNow = car != nullptr ? soundOfSiren() : std::nullopt;

    static bool s_hadCar = false;
    if (std::exchange(s_hadCar, car != nullptr) && car == nullptr)
        forgetHealth();
    if (car == nullptr)
        return;
    const Aids aids = aidsOf(*vehicle, seconds);
    const float health = healthOf(*vehicle);
    const std::lock_guard lock(g_mutex);
    if (vehicle->number != g_car) {
        beginAnew(vehicle->number);
        g_velocity = car->velocity;
    }
    feelPush(*car, seconds);
    const Vec3& forward = car->frame.forward;
    const std::pair<std::string_view, Value> now[] = {
        {"speed", rounded(car->speed)},
        {"kmh", rounded(car->speed * 3.6f)},
        {"mph", rounded(car->milesPerHour)},
        {"revs", rounded(car->revs, 10)},
        {"rev_limit", rounded(car->revLimit, 10)},
        {"gear", static_cast<int>(car->gear)},
        {"throttle", rounded(car->throttle)},
        {"brake", rounded(car->brake)},
        {"steering", rounded(car->steering)},
        {"hands", rounded(handsOf(*car), 100)},
        {"engine", car->revs > 0},
        {"handbrake", car->isHandbrakeOn},
        {"on_ground", car->isOnTheGround},
        {"g", Value::List{rounded(g_acceleration.x, 1000), rounded(g_acceleration.y, 1000), rounded(g_acceleration.z, 1000)}},
        {"place", Value::List{rounded(car->frame.place.x, 100), rounded(car->frame.place.y, 100), rounded(car->frame.place.z, 100)}},
        {"heading", rounded(std::atan2(forward.x, forward.z) * 180 / std::numbers::pi_v<float>, 10)},
        {"seconds", rounded(g_seconds, 1000)},
        {"health", rounded(health, 100)},
        {"smoke", smokeOf(*vehicle)},
        {"paddle_left", rounded(pull.left, 100)},
        {"paddle_right", rounded(pull.right, 100)},
        {"tc_active", aids.isSpinning},
        {"esc_active", aids.isSliding},
        {"abs_active", aids.isLocking},
        {"signal_left_lamp", blink.isLeftOn},
        {"signal_right_lamp", blink.isRightOn},
        {"siren_lamps", std::move(siren)},
    };
    for (const auto& [name, value] : now)
        put(name, value, true);
    for (const auto& [name, isOn] : switched)
        put(name, isOn, false);
    if (soundNow)
        put(kSirenSound, *soundNow, false);
    for (auto& [name, value] : dials) // the values of its settings come first, and then what somebody has written
        if (const auto entry = g_entries.find(name); entry == g_entries.end() || entry->second.value.isNothing())
            put(name, std::move(value), false);
}

} // namespace addon
