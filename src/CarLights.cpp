#include "CarLights.hpp"

#include "AddOns.hpp"
#include "Controls.hpp"
#include "Driver.hpp"
#include "Electrics.hpp"
#include "Glow.hpp"
#include "Guard.hpp"
#include "Hook.hpp"
#include "Horns.hpp"
#include "LampFlares.hpp"
#include "LampLook.hpp"
#include "Lights.hpp"
#include "LightTalk.hpp"
#include "Log.hpp"
#include "NetTalk.hpp"
#include "OwnSettings.hpp"
#include "RoadLights.hpp"
#include "Shine.hpp"
#include "Text.hpp"
#include "game/Cars.hpp"
#include "game/Flares.hpp"
#include "game/Lamps.hpp"
#include "game/Player.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <format>
#include <initializer_list>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <numbers>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace addon {
namespace {

enum LampKind : int { kHeadLight = 26, kRearLight, kFogLight, kBrakeLight, kReverseLight, kRunningLight, kSignalLight, kRearAndBrakeLight };
constexpr std::string_view kLowBeam = "lowbeam", kHighBeam = "highbeam"; ///< lamps with names of our own: e_LowBeam_Left, e_HighBeam_Right_2
constexpr std::string_view kCabinLight = "cabinlight"; ///< ... e_CabinLight_Reading_Left

struct Side {
    bool isLeft, isRight;
};
Side sideOf(int place)
{
    constexpr int kLeft[] = {1, 3, 5, 11, 14}, kRight[] = {2, 4, 6, 12, 15};
    return {std::ranges::find(kLeft, place) != std::end(kLeft), std::ranges::find(kRight, place) != std::end(kRight)};
}

/// Whether a lamp is at the back of a car.
bool isAtBack(int kind, int place)
{
    constexpr int kBack[] = {3, 4, 9, 14, 15};
    return kind == kRearLight || kind == kBrakeLight || kind == kReverseLight || kind == kRearAndBrakeLight || std::ranges::find(kBack, place) != std::end(kBack);
}

/// A car of the race.
struct Lit {
    const blur::CarParts* parts = nullptr;
    int number = 0;
    bool isOwn = false; ///< the player's on this PC
    Switches switches;
    std::shared_ptr<const CarLightSetup> written; ///< what its file says. Null: it has none
    CarLightSetup setup;                          ///< ... with what the plugin adds
    std::uint32_t signature = 0;                  ///< of that
    float blinking = 0; ///< seconds since its indicators have begun
    float time = 0;     ///< seconds
    std::vector<const blur::Part*> changed; ///< lamps that aren't as the game has them
    /// A lamp of a siren, and how it would be without that: so the light that it throws on the road stays as it is.
    struct Steady {
        const blur::Part* part;
        float lit;
    };
    std::vector<Steady> steady;
    /// A part that goes round.
    struct Turning {
        Frame shut;
        float degrees = 0;
    };
    std::map<const blur::Part*, Turning> turning;

    bool isHighBeamOn() const { return switches.highBeams.value_or(false); }
};

std::mutex g_mutex; ///< a plugin or a script may ask from any thread
std::map<int, std::shared_ptr<const CarLightSetup>> g_setups; ///< by the number of the car
Switches g_own;
int g_ownCar = 0; ///< the car those are for
std::map<const blur::CarParts*, Lit> g_lit;
LightTalk g_talk;
std::map<std::uint8_t, LightNews> g_heard; ///< from the other players of a race, by the number of the car there
std::optional<LightNews> g_ownNews;        ///< what they get to know
bool g_isTogether = true;
bool g_isBroken = false;

int(__fastcall* g_lookOfPart)(void*, void*, void*, void*, int, int) = nullptr;
void(__fastcall* g_readyCar)(blur::CarParts*, void*) = nullptr;
void(__fastcall* g_throwLight)(const blur::Vehicle*, void*) = nullptr;
void(__fastcall* g_showCameras)(void*, void*, float) = nullptr;
void(__fastcall* g_netStep)(void*, void*, float) = nullptr;
bool(__fastcall* g_hearOnce)(void*, void*, const blur::NetMessage*, std::uint32_t, const void*, std::uint32_t, void*) = nullptr;

/// How a lamp is drawn, in the game's data.
struct LampRecord {
    int kind = blur::Lamp::kLamp;
    float colour[3]{1, 1, 1};
    float strength = 0; ///< it stays dark until this plugin switches it on
};
const LampRecord g_darkLamp;

/// The game's own indicators are no lamps: it only draws their glass. Neither are parts with names that it doesn't know.
int __fastcall onLookOfPart(void* looks, void* unused, void* own, void* usual, int kind, int place)
{
    if (kind == kSignalLight || isOwnLamp({kind, place}))
        return static_cast<int>(reinterpret_cast<std::uintptr_t>(&g_darkLamp));
    return g_lookOfPart(looks, unused, own, usual, kind, place);
}

/// How the indicator at the back of a side is done in a car that has none: with its brake light, or else its tail light.
std::vector<PartNumbers> insteadOfRear(const blur::CarParts& car, const std::vector<NumberedLamp>& numbered, bool isLeft)
{
    const std::initializer_list<int> places = isLeft ? std::initializer_list<int>{3, 5, 14, 11} : std::initializer_list<int>{4, 6, 15, 12};
    for (const int kind : {kBrakeLight, kRearLight, kRearAndBrakeLight})
        for (const int place : places) {
            std::vector<PartNumbers> found;
            if (partIn(car, {kind, place}) != nullptr)
                found.push_back({kind, place});
            for (const NumberedLamp& lamp : numbered)
                if (lamp.kind == kind && lamp.place == place && partIn(car, lamp.part) != nullptr)
                    found.push_back(lamp.part);
            if (!found.empty())
                return found;
        }
    return {};
}

/// All lamps that blink on one side.
struct Blinking {
    const blur::Part* part;
    int borrowed;    ///< what kind of lamp it is otherwise: headlight, brake light. 0: only an indicator
    int place;       ///< of the game's: front left, back right
    int number = 1;  ///< of several in one place: the first one is lit first
};
std::vector<Blinking> blinkingIn(const blur::CarParts& car, const CarLightSetup& setup, bool isLeft)
{
    std::vector<Blinking> found;
    const std::vector<NumberedLamp> numbered = numberedLamps();
    const auto add = [&](PartNumbers numbers, int place, int number) {
        const blur::Part* const part = partIn(car, numbers);
        if (part != nullptr && std::ranges::none_of(found, [part](const Blinking& one) { return one.part == part; })) {
            const auto lamp = std::ranges::find(numbered, numbers, &NumberedLamp::part);
            const int kind = lamp != numbered.end() ? lamp->kind : isOwnLamp(numbers) ? kSignalLight : numbers.kind;
            found.push_back({part, kind != kSignalLight ? kind : 0, place, number});
        }
        return part != nullptr;
    };
    /// All that are called like this place, with a number behind it or without.
    const auto addPlace = [&](int place) {
        bool isThere = add({kSignalLight, place}, place, 1);
        for (const NumberedLamp& lamp : numbered)
            if (lamp.kind == kSignalLight && lamp.place == place)
                isThere = add(lamp.part, place, lamp.number) || isThere;
        return isThere;
    };
    bool hasRear = false;
    const std::pair<SignalPlace, SignalPlace> places[] = {{kFrontLeft, kFrontRight}, {kRearLeft, kRearRight}, {kSideLeft, kSideRight}};
    bool isReplaced[blur::kPlaces]{};
    for (const auto& [left, right] : places) {
        const SignalPlace place = isLeft ? left : right;
        int number = 0;
        for (const PartNumbers& part : setup.indicators.instead[place]) {
            isReplaced[place] = add(part, place, ++number) || isReplaced[place];
            hasRear = hasRear || (left == kRearLeft && isReplaced[place]);
        }
    }
    for (int place = 1; place < blur::kPlaces; ++place) {
        const Side side = sideOf(place);
        if ((isLeft ? side.isLeft : side.isRight) && !isReplaced[place] && addPlace(place))
            hasRear = hasRear || place == (isLeft ? 3 : 4) || place == (isLeft ? 14 : 15);
    }
    if (!hasRear)
        for (const PartNumbers& part : insteadOfRear(car, numbered, isLeft))
            add(part, isLeft ? kRearLeft : kRearRight, 1);
    return found;
}

/// Whether the indicators of a car are lit at this moment. Of several in one place each one follows the one before it; all go out together.
bool isBlinkOn(const Lit& car, int number = 1)
{
    constexpr float kShare = 0.55f; // of the time
    const float perSecond = car.setup.indicators.perMinute / 60, turn = car.blinking * perSecond, now = turn - std::floor(turn);
    return car.switches.signal != Signal::None && now < kShare && now >= std::min(static_cast<float>(number - 1) * car.setup.indicators.step * perSecond, kShare * 0.8f);
}

/// Whether a lamp of a siren is lit at this moment.
bool isLitIn(const Sequence& sequence, float time)
{
    const auto step = static_cast<std::size_t>(time * sequence.perSecond);
    return sequence.pattern[step % sequence.pattern.size()];
}

void light(Lit& car, const blur::Part& part, float lit)
{
    blur::Lamp& lamp = *part.lamp;
    const bool isOwn = isOwnLamp({part.kind, part.place});
    if (part.kind == kSignalLight || isOwn)
        lamp.strength = 1;
    lamp.lit = lit;
    if (isOwn)
        blur::handToShaders(lamp);
    if (std::ranges::find(car.changed, &part) == car.changed.end())
        car.changed.push_back(&part);
}

/// As the game would have it.
void giveBack(const blur::Part& part)
{
    if (part.element == nullptr || !blur::isLamp(part))
        return;
    part.lamp->lit = blur::howFarIsOn(part).value_or(part.kind == kRunningLight ? 1.0f : 0.0f); // that one is always on in the game
    if (isOwnLamp({part.kind, part.place}))
        blur::handToShaders(*part.lamp);
}

/// What the headlights shall be: they are on with both beams.
std::optional<bool> wantedHeadlights(const Switches& switches) { return switches.highBeams.value_or(false) ? std::optional(true) : switches.headlights; }
/// And the tail lights: they go with the headlights, unless a script says otherwise.
std::optional<bool> wantedTailLights(const Switches& switches) { return switches.taillights ? switches.taillights : wantedHeadlights(switches); }

/// A lamp with a number goes on and off with those of its kind that have none, and is as bright.
void lightNumbered(Lit& car)
{
    for (const NumberedLamp& lamp : numberedLamps()) {
        const blur::Part* const part = lamp.kind != kSignalLight ? partIn(*car.parts, lamp.part) : nullptr;
        if (part == nullptr || !blur::isLamp(*part))
            continue;
        light(car, *part, lamp.kind == kRunningLight ? 1 : blur::howFarIsOn(*car.parts, lamp.kind).value_or(0));
        const blur::Part* const usual = partIn(*car.parts, {lamp.kind, lamp.place});
        if (usual != nullptr && blur::isLamp(*usual) && usual->lamp->strength > 0) {
            part->lamp->strength = usual->lamp->strength;
            blur::handToShaders(*part->lamp);
        }
    }
}

/// The lamps for one beam alone, as bright as those of the game, e_HeadLight_..., which are on with both.
void lightBeams(Lit& car)
{
    const auto& headlights = car.parts->parts[kHeadLight].places;
    const auto usual = std::ranges::find_if(headlights, [](const blur::Part& part) { return part.element != nullptr && blur::isLamp(part) && part.lamp->strength > 0; });
    const float strength = usual != std::end(headlights) ? usual->lamp->strength : 1;
    const auto lightAll = [&](std::string_view name, bool isOn) {
        for (const PartNumbers& numbers : ownPartsCalled(name))
            if (const blur::Part* const part = partIn(*car.parts, numbers); part != nullptr && blur::isLamp(*part)) {
                light(car, *part, isOn ? 1.0f : 0.0f);
                part->lamp->strength = strength;
                blur::handToShaders(*part->lamp);
            }
    };
    lightAll(kLowBeam, car.parts->hasLowBeam && !car.isHighBeamOn());
    lightAll(kHighBeam, car.isHighBeamOn());
}

bool hasFogLights(const blur::CarParts& car)
{
    return std::ranges::any_of(car.parts[kFogLight].places, [](const blur::Part& part) { return part.element != nullptr; })
        || std::ranges::any_of(numberedLamps(), [&car](const NumberedLamp& lamp) { return lamp.kind == kFogLight && partIn(car, lamp.part) != nullptr; });
}

/// In the game the running lights are always on. At the back they are tail lights, and go out with them.
void lightRunningLights(Lit& car)
{
    if (wantedTailLights(car.switches).value_or(true))
        return;
    const auto putOut = [&car](PartNumbers numbers, int place) {
        if (const blur::Part* const part = partIn(*car.parts, numbers); part != nullptr && blur::isLamp(*part) && isAtBack(kRunningLight, place))
            light(car, *part, 0);
    };
    for (int place = 0; place < blur::kPlaces; ++place)
        putOut({kRunningLight, place}, place);
    for (const NumberedLamp& lamp : numberedLamps())
        if (lamp.kind == kRunningLight)
            putOut(lamp.part, lamp.place);
}

void lightSiren(Lit& car)
{
    car.steady.clear();
    for (std::size_t i = 0; i < car.setup.sequences.size(); ++i) {
        const Sequence& sequence = car.setup.sequences[i];
        if ((car.switches.sequences >> i & 1) == 0)
            continue;
        for (const PartNumbers& numbers : sequence.lamps)
            if (const blur::Part* const part = partIn(*car.parts, numbers); part != nullptr && blur::isLamp(*part)) {
                if (std::ranges::find(car.steady, part, &Lit::Steady::part) == car.steady.end())
                    car.steady.push_back({part, part->lamp->lit});
                light(car, *part, isLitIn(sequence, car.time) ? sequence.brightness : 0);
                blur::handToShaders(*part->lamp);
            }
    }
}

/// The lamps in the cabin, each with a switch of its own.
void lightCabin(Lit& car)
{
    for (const PartNumbers& numbers : ownPartsCalled(kCabinLight))
        if (const blur::Part* const part = partIn(*car.parts, numbers); part != nullptr && blur::isLamp(*part))
            light(car, *part, cabinLamp(car.number, nameOfPart(numbers).substr(kCabinLight.size()), part->element->seat.toWorld(blur::middleOf(*part))));
}

/// All lamps of a car, right after the game has switched them.
void lightCar(Lit& car)
{
    for (const blur::Part* const part : std::exchange(car.changed, {}))
        giveBack(*part);
    if (wantedTailLights(car.switches)) // the game only looks at these when somebody brakes
        for (const blur::Part& part : car.parts->parts[kRearAndBrakeLight].places)
            giveBack(part);
    lightNumbered(car);
    lightRunningLights(car);
    lightBeams(car);
    lightSiren(car); // before the indicators: somebody who turns off wants to be seen
    const bool isOn = isBlinkOn(car);
    for (const bool isLeft : {true, false}) {
        const Signal own = isLeft ? Signal::Left : Signal::Right;
        if (car.switches.signal != own && car.switches.signal != Signal::Hazard)
            continue;
        for (const auto& [part, borrowed, place, number] : blinkingIn(*car.parts, car.setup, isLeft)) {
            if (!blur::isLamp(*part))
                continue;
            const float usual = borrowed != 0 ? blur::howFarIsOn(*car.parts, borrowed).value_or(0) : 0, dim = car.setup.indicators.dim;
            const float bright = borrowed == 0 ? 1 : usual > 0 ? usual + dim * 0.5f : dim;
            light(car, *part, isBlinkOn(car, number) ? bright : 0.0f);
        }
    }
    const std::optional<PartNumbers> hazardButton = knownNumbersOfOwnPart("HazardButton");
    constexpr float kFaint = 0.25f; // so one finds the button at night
    if (hazardButton)
        if (const blur::Part* const button = partIn(*car.parts, *hazardButton); button != nullptr && blur::isLamp(*button))
            light(car, *button, car.switches.signal == Signal::Hazard && isOn ? 1.0f : kFaint);
    lightCabin(car);
}

/// Puts the parts that go round where they are in this picture, before the game works out where that is in the world.
void turnParts(Lit& car)
{
    for (const Rotation& rotation : car.setup.rotations) {
        const blur::Part* const part = partIn(*car.parts, rotation.part);
        const auto turning = part != nullptr ? car.turning.find(part) : car.turning.end();
        if (turning == car.turning.end() || part->isGone)
            continue;
        const Frame carried = part->parent != nullptr && part->parent->element != nullptr ? part->parent->element->seat : Frame{};
        const Vec3 point = rotation.point.value_or(part->element->seat.toWorld(blur::middleOf(*part)));
        const float angle = turning->second.degrees * std::numbers::pi_v<float> / 180;
        const_cast<blur::Part*>(part)->seat = turning->second.shut.turnedAround(carried.toLocal(point), carried.directionToLocal(rotation.axis), angle);
    }
}

/// What the game has for its headlights, fog lights or tail lights, and what it gets to see instead.
struct Beam {
    bool ofGame = false, shown = false;

    explicit Beam(bool isOn) : ofGame(isOn), shown(isOn) {}
};
struct Beams {
    Beam low, high, tail;
};
void switchBeam(bool& beam, Beam& last, std::optional<bool> wanted)
{
    if (beam != last.shown) // new from the game
        last.ofGame = beam;
    beam = last.shown = wanted.value_or(last.ofGame);
}
std::map<const blur::CarParts*, Beams> g_beams;

void __fastcall onReadyCar(blur::CarParts* car, void* unused)
{
    auto before = [car] {
        if (const auto lit = g_lit.find(car); lit != g_lit.end()) {
            Beams& beams = g_beams.try_emplace(car, Beams{Beam(car->hasLowBeam), Beam(car->hasHighBeam), Beam(car->hasTailLights)}).first->second;
            switchBeam(car->hasLowBeam, beams.low, wantedHeadlights(lit->second.switches));
            switchBeam(car->hasHighBeam, beams.high, lit->second.switches.fogLights); // (the game switches nothing but fog lights with that)
            switchBeam(car->hasTailLights, beams.tail, wantedTailLights(lit->second.switches));
            for (const Lit::Steady& one : lit->second.steady) // see onThrowLight(): for one part of that light the game looks at its lamps here
                if (one.part->element != nullptr && blur::isLamp(*one.part))
                    one.part->lamp->lit = one.lit;
            turnParts(lit->second);
        }
    };
    auto after = [car] {
        if (const auto lit = g_lit.find(car); lit != g_lit.end())
            lightCar(lit->second);
    };
    Crash crash;
    const auto attempt = [&crash](auto& work) { // (the lock is outside: after a crash in there nobody would open it again)
        const std::lock_guard lock(g_mutex);
        if (!g_isBroken && !runGuarded(work, crash))
            g_isBroken = true;
    };
    attempt(before);
    g_readyCar(car, unused);
    attempt(after);
    static bool s_isTold = false;
    if (g_isBroken && !std::exchange(s_isTold, true))
        failure("The lamps of the cars went wrong ({}). Indicators stay off until the next start.", crash.describe());
}

/// Here the game works out what the lamps of a car throw on the road: one big picture of light for each headlight. With a siren it would jump on and
/// off in front of the car. So it gets to see how the lamps are without the siren.
void __fastcall onThrowLight(const blur::Vehicle* vehicle, void* unused)
{
    std::vector<std::pair<blur::Lamp*, float>> flashing;
    auto calm = [&] {
        const auto car = vehicle->drawn != nullptr ? g_lit.find(blur::partsOf(*vehicle)) : g_lit.end();
        if (car == g_lit.end())
            return;
        for (const Lit::Steady& one : car->second.steady)
            if (one.part->element != nullptr && blur::isLamp(*one.part))
                flashing.emplace_back(one.part->lamp, std::exchange(one.part->lamp->lit, one.lit));
    };
    {
        const std::lock_guard lock(g_mutex);
        if (Crash crash; !g_isBroken && !runGuarded(calm, crash)) {
            g_isBroken = true;
            failure("The light of a siren went wrong ({}). Indicators stay off until the next start.", crash.describe());
        }
    }
    g_throwLight(vehicle, unused);
    for (const auto& [lamp, lit] : flashing)
        lamp->lit = lit;
}

/// The way a lamp shines: to where its place in the name says.
Vec3 facingOf(int place, const Frame& car)
{
    switch (place) {
    case 1:
    case 2:
    case 8: return car.forward;
    case 3:
    case 4:
    case 9: return car.forward * -1;
    default: { // a mirror: outwards, and forwards
        const float side = sideOf(place).isLeft ? -1.0f : 1.0f;
        return normalized(car.right * side + car.forward * 0.8f, car.forward);
    }
    }
}

/// What a lamp of the game usually looks like: for one whose picture can't be read, and for those of other cars of the same kind, when a page draws the
/// lamps of the player's own car.
LampLook usualLook(int kind)
{
    constexpr Colour kAmber{1, 0.25f, 0.001f}, kRed{1, 0.001f, 0.001f}, kWhite{1, 0.95f, 0.85f};
    const bool isRed = kind == kRearLight || kind == kBrakeLight || kind == kRearAndBrakeLight;
    return {.colour = kind == kSignalLight ? kAmber : isRed ? kRed : kWhite};
}

/// How a lamp is, for what it does around itself. Nothing: it is dark.
std::optional<ShiningLamp> shiningLamp(const Lit& car, const blur::Part& part, int kind, int place)
{
    if (!blur::isLamp(part) || part.isGone || (!car.isOwn && part.lamp->lit <= 0)) // (only on the player's own car a page can draw a lamp that is off)
        return std::nullopt;
    ShiningLamp lamp{.part = &part, .look = usualLook(kind), .lit = part.lamp->lit};
    if (const std::optional<LampLook> look = lookOf(part); look && (car.isOwn || !look->isLive)) {
        lamp.look = *look;
        if (look->isLive) // the page alone says how bright it is
            lamp.lit = 1;
    }
    if (lamp.lit <= 0 || lamp.look.brightness <= 0)
        return std::nullopt;
    const bool isNamedByUs = kind == 0;
    lamp.facing = car.turning.contains(&part) ? part.shown.forward : isNamedByUs ? Vec3{} : isAtBack(kind, place) ? car.parts->frame.forward * -1 : facingOf(place, car.parts->frame);
    return lamp;
}

/// Which lamp of the game it is, also when it has a number behind its name. Kind 0: it has a name of our own, Siren 1.
std::pair<int, int> gameLampOf(PartNumbers part, const std::vector<NumberedLamp>& numbered)
{
    if (const auto lamp = std::ranges::find(numbered, part, &NumberedLamp::part); lamp != numbered.end())
        return {lamp->kind, lamp->place};
    return isOwnLamp(part) ? std::pair{0, 0} : std::pair{part.kind, part.place};
}

/// The group of a lamp that the game switches by itself.
LampGroup groupOf(const blur::Part& lamp, int kind)
{
    constexpr float kBraking = 1.5f; // of a tail light that is a brake light, too
    return kind == kHeadLight ? LampGroup::Headlights
         : kind == kFogLight ? LampGroup::FogLights
         : kind == kBrakeLight || (kind == kRearAndBrakeLight && lamp.lamp != nullptr && lamp.lamp->lit > kBraking) ? LampGroup::BrakeLights
         : kind == kReverseLight ? LampGroup::ReversingLights
         : kind == kRunningLight ? LampGroup::RunningLights
                                 : LampGroup::TailLights;
}

/// What an indicator in this place does around itself.
const Shine& shineOfIndicator(const CarLightSetup& setup, int place)
{
    const bool isFront = place == kFrontLeft || place == kFrontRight, isRear = place == kRearLeft || place == kRearRight || place == 14 || place == 15;
    return setup.indicators.shines[isFront ? IndicatorSetup::kFront : isRear ? IndicatorSetup::kRear : IndicatorSetup::kMirrors];
}

/// The flare of a lamp while a siren flashes it. As long as nobody has written one for that, it is the one that the lamp has without a siren, and none when it
/// has none. Lamps that are there only for the siren have its own.
const FlareSetup& flareInSiren(const CarLightSetup& setup, const Sequence& sequence, const blur::Part& part, int kind, int place)
{
    const auto isCalled = [&part](std::string_view name) {
        const std::vector<PartNumbers> all = ownPartsCalled(name);
        return std::ranges::find(all, PartNumbers{part.kind, part.place}) != all.end();
    };
    if (sequence.shine.flare.isWritten)
        return sequence.shine.flare;
    if (kind == 0)
        return isCalled(kHighBeam) ? setup.of(LampGroup::HighBeam).flare : isCalled(kLowBeam) ? setup.of(LampGroup::LowBeam).flare : sequence.shine.flare;
    return kind == kSignalLight ? shineOfIndicator(setup, place).flare : setup.of(groupOf(part, kind)).flare;
}

/// What a flare looks like. The usual ones are those that the game itself would give a lamp of this kind in this place.
std::optional<GameFlare> pictureOf(const FlareSetup& setup, int kind, int place)
{
    const bool isUsual = setup.picture && !setup.isWritten, isInMiddle = place == 7 || place == 9 || place == 10;
    if (isUsual && (kind == kBrakeLight || kind == kRearAndBrakeLight))
        return isInMiddle ? GameFlare::CentreBrakeLight : GameFlare::BrakeLight;
    return setup.picture;
}

/// The lamps that the high beam comes from: its own ones, or else the headlights.
std::vector<ShiningLamp> highBeamOf(const Lit& car)
{
    std::vector<ShiningLamp> lamps;
    const auto add = [&](const blur::Part& part) {
        if (const std::optional<ShiningLamp> lamp = shiningLamp(car, part, kHeadLight, 0))
            lamps.push_back(*lamp);
    };
    for (const PartNumbers& numbers : ownPartsCalled(kHighBeam))
        if (const blur::Part* const part = partIn(*car.parts, numbers))
            add(*part);
    if (lamps.empty())
        for (const blur::Part& part : car.parts->parts[kHeadLight].places)
            if (part.element != nullptr)
                add(part);
    return lamps;
}

/// Everything that shines around the lamps of a car.
void addShineOf(const Lit& car, bool isNear, ShineOfCar& all)
{
    const std::vector<NumberedLamp> numbered = numberedLamps();
    std::vector<ShiningLamp> lamps;
    std::set<const blur::Part*> done; // whoever comes first has the lamp: an indicator, a siren, and then what it is otherwise
    std::vector<const blur::Part*> kept; // with the flare that the game itself has made for them
    for (const blur::FlareOfLamp& one : blur::flaresOfLamps(*car.parts))
        if (one.lamp != nullptr && one.made.isThere() && one.lamp->kind >= kHeadLight && one.lamp->kind <= kRearAndBrakeLight) // (number plates can have one, too)
            (car.setup.of(groupOf(*one.lamp, one.lamp->kind)).flare.isWritten ? all.withoutFlare : kept).push_back(one.lamp);
    const auto add = [&](const blur::Part& part, const FlareSetup& flare, const CookieSetup* cookie, int kind, int place) {
        const bool needsFlare = flare.isOn && std::ranges::find(kept, &part) == kept.end(), throwsLight = cookie != nullptr && cookie->isOn;
        if ((!needsFlare && !throwsLight) || !done.insert(&part).second)
            return;
        if (std::optional<ShiningLamp> lamp = shiningLamp(car, part, kind, place)) {
            lamp->cookie = throwsLight ? cookie : nullptr;
            lamp->flare = needsFlare ? &flare : nullptr;
            lamp->picture = pictureOf(flare, kind, place);
            lamps.push_back(*lamp);
        }
    };
    for (const bool isLeft : {true, false}) {
        if (car.switches.signal != (isLeft ? Signal::Left : Signal::Right) && car.switches.signal != Signal::Hazard)
            continue;
        for (const auto& [part, borrowed, place, number] : blinkingIn(*car.parts, car.setup, isLeft)) {
            const Shine& shine = shineOfIndicator(car.setup, place);
            add(*part, shine.flare, &shine.cookie, borrowed != 0 ? borrowed : kSignalLight, place);
        }
    }
    for (std::size_t i = 0; i < car.setup.sequences.size(); ++i)
        if ((car.switches.sequences >> i & 1) != 0)
            for (const PartNumbers& numbers : car.setup.sequences[i].lamps)
                if (const blur::Part* const part = partIn(*car.parts, numbers); part != nullptr) {
                    const auto [kind, place] = gameLampOf(numbers, numbered);
                    const Sequence& sequence = car.setup.sequences[i];
                    add(*part, flareInSiren(car.setup, sequence, *part, kind, place), &sequence.shine.cookie, kind, place);
                }
    constexpr int kFront = 8; // of places
    for (const PartNumbers& numbers : ownPartsCalled(kLowBeam))
        if (const blur::Part* const part = partIn(*car.parts, numbers))
            add(*part, car.setup.of(LampGroup::LowBeam).flare, &car.setup.of(LampGroup::LowBeam).cookie, kHeadLight, kFront);
    for (const PartNumbers& numbers : ownPartsCalled(kHighBeam))
        if (const blur::Part* const part = partIn(*car.parts, numbers))
            add(*part, car.setup.of(LampGroup::HighBeam).flare, nullptr, kHeadLight, kFront); // its light: addHighBeam()
    const auto addUsual = [&](PartNumbers numbers, int kind, int place) {
        const blur::Part* const part = partIn(*car.parts, numbers);
        if (part == nullptr || !blur::isLamp(*part) || kind == kSignalLight)
            return;
        const Shine& shine = car.setup.of(groupOf(*part, kind));
        add(*part, shine.flare, kind != kHeadLight ? &shine.cookie : nullptr, kind, place); // (the light of the headlights is the game's own: headlightsOf())
    };
    for (int kind = kHeadLight; kind <= kRearAndBrakeLight; ++kind)
        for (int place = 0; place < blur::kPlaces; ++place)
            addUsual({kind, place}, kind, place);
    for (const NumberedLamp& lamp : numbered)
        addUsual(lamp.part, lamp.kind, lamp.place);

    addShine(*car.parts, lamps, isNear, all);
    if (isNear && car.isHighBeamOn())
        addHighBeam(*car.parts, car.setup.of(LampGroup::HighBeam).cookie, highBeamOf(car), all);
}

/// Lamps for a siren in a car whose file has none: every pair of lamps has a pattern of its own, and its left one is lit while the right one is dark. So have
/// several in one place, by their numbers. At the front only what is there for that blinks, and the indicators: the headlights, and what belongs to them, stay
/// as they are. So do the reversing lights.
std::vector<Sequence> usualSequences(const blur::CarParts& car)
{
    constexpr int kMostSirens = 12;
    constexpr std::size_t kMost = 32;
    struct Pattern {
        std::string_view left, right;
        float perSecond;
    };
    constexpr Pattern kPatterns[] = {{"10100000", "00001010", 10}, {"11001100", "00110011", 8}, {"10000100", "01000010", 12},
                                     {"11110000", "00001111", 9},  {"10101000", "00010101", 14}, {"11011000", "00000110", 11}};
    std::vector<Sequence> sequences;
    std::map<std::tuple<int, int, int>, std::size_t> patternOf; // by the kind of lamp, the end of the car, and the number of the lamp there
    const auto add = [&](PartNumbers numbers, int kind, int end, int number, bool isLeft) {
        const std::size_t pattern = patternOf.try_emplace({kind, end, number}, patternOf.size() % std::size(kPatterns)).first->second;
        const std::string name = std::format("{} {} {} {}", kind, end, number, isLeft ? "left" : "right");
        auto sequence = std::ranges::find(sequences, name, &Sequence::name);
        if (sequence == sequences.end()) {
            if (sequences.size() == kMost)
                return;
            sequence = sequences.insert(sequences.end(), {.name = name, .perSecond = kPatterns[pattern].perSecond});
            sequence->pattern.clear();
            for (const char step : isLeft ? kPatterns[pattern].left : kPatterns[pattern].right)
                sequence->pattern.push_back(step == '1');
        }
        sequence->lamps.push_back(numbers);
    };
    for (int i = 1; i <= kMostSirens; ++i) // the first two are a pair, and the next two
        if (const auto numbers = knownNumbersOfOwnPart(std::format("Siren {}", i)); numbers && partIn(car, *numbers) != nullptr)
            add(*numbers, 0, (i - 1) / 2, 1, i % 2 == 1);
    const auto addLamp = [&](PartNumbers numbers, int kind, int place, int number) {
        const Side side = sideOf(place);
        const bool isBack = isAtBack(kind, place), isMeant = (isBack && kind != kReverseLight) || kind == kSignalLight;
        if (isMeant && partIn(car, numbers) != nullptr && (side.isLeft || side.isRight))
            add(numbers, kind, isBack ? 2 : place == 1 || place == 2 ? 0 : 1, number, side.isLeft);
    };
    for (int kind = kRearLight; kind <= kRearAndBrakeLight; ++kind)
        for (int place = 1; place < blur::kPlaces; ++place)
            addLamp({kind, place}, kind, place, 1);
    for (const NumberedLamp& lamp : numberedLamps())
        addLamp(lamp.part, lamp.kind, lamp.place, lamp.number);
    return sequences;
}

/// How the light of a car's headlights is.
Headlights headlightsOf(const Lit& car)
{
    const auto lamps = std::span(car.parts->parts[kHeadLight].places);
    const auto lamp = std::ranges::find_if(lamps, [](const blur::Part& part) { return part.element != nullptr && part.mesh != nullptr; });
    const CookieSetup& setup = car.setup.of(LampGroup::Headlights).cookie;
    return addon::headlightsOf(setup, lamp != lamps.end() && !setup.colour ? lookOf(*lamp).value_or(usualLook(kHeadLight)) : usualLook(kHeadLight));
}

/// Which patterns run and which parts turn, by what is in electrics.values.
void readSequences(const CarLightSetup& setup, Switches& switches)
{
    const auto isOn = [](const std::string& name) {
        const std::optional<Value> value = name.empty() ? Value(true) : electric(name);
        return value && value->isOn();
    };
    switches.sequences = switches.rotations = 0;
    for (std::size_t i = 0; i < setup.sequences.size(); ++i)
        switches.sequences |= isOn(setup.sequences[i].when) ? 1u << i : 0;
    for (std::size_t i = 0; i < setup.rotations.size(); ++i) {
        const Rotation& rotation = setup.rotations[i];
        switches.rotations |= isOn(rotation.when) ? 1u << i : 0;
        if (i < switches.speeds.size() && !rotation.speedOf.empty()) {
            const std::optional<Value> speed = electric(rotation.speedOf);
            switches.speeds[i] = static_cast<float>(std::clamp(speed ? speed->number().value_or(0) : 0, -36000.0, 36000.0));
        }
    }
}

/// How far the parts have gone round since the picture before.
void turnOn(Lit& car, float seconds)
{
    for (std::size_t i = 0; i < car.setup.rotations.size(); ++i) {
        const Rotation& rotation = car.setup.rotations[i];
        const blur::Part* const part = partIn(*car.parts, rotation.part);
        if ((car.switches.rotations >> i & 1) == 0 || part == nullptr)
            continue;
        Lit::Turning& turning = car.turning.try_emplace(part, Lit::Turning{part->seat}).first->second;
        const float speed = rotation.speedOf.empty() ? rotation.speed : i < car.switches.speeds.size() ? car.switches.speeds[i] : 0;
        turning.degrees = std::fmod(turning.degrees + speed * seconds, 360.0f);
    }
}

/// What somebody has written into electrics.values for the car.
void readDials(Switches& switches)
{
    const std::optional<Value> strength = electric("underglow_strength"), colour = electric("underglow_colour");
    const std::optional<double> number = strength ? strength->number() : std::nullopt;
    switches.underglowStrength = number ? std::optional(static_cast<float>(std::clamp(*number, 0.0, 10.0))) : std::nullopt;
    switches.underglowColour.reset();
    if (const std::string* const text = colour ? colour->as<std::string>() : nullptr; text != nullptr && compareNoCase(*text, "Paint") != 0) {
        try {
            switches.underglowColour = colourIn(*text);
        } catch (const std::exception&) {
            return; // it may be half written
        }
    } else if (const Value::List* const parts = colour ? colour->as<Value::List>() : nullptr; parts != nullptr && parts->size() == 3) {
        std::array<float, 3> levels{};
        for (std::size_t i = 0; i < 3; ++i)
            levels[i] = static_cast<float>(std::clamp((*parts)[i].number().value_or(0), 0.0, 1.0));
        switches.underglowColour = levels;
    }
}

/// What the player has pressed since the picture before. With g_mutex.
void usePressed(const Pressed& pressed, const Lit& car)
{
    const auto isPressed = [&](Control control) { return pressed.once[static_cast<std::size_t>(control)]; };
    constexpr std::pair<Control, Signal> kSignals[] = {{Control::Left, Signal::Left}, {Control::Right, Signal::Right}, {Control::Hazard, Signal::Hazard}};
    for (const auto& [control, signal] : kSignals)
        if (isPressed(control))
            g_own.signal = g_own.signal == signal ? Signal::None : signal;
    if (isPressed(Control::Headlights)) { // low beam, high beam, off
        const bool isLow = g_own.headlights.value_or(car.parts->hasLowBeam), isHigh = g_own.highBeams.value_or(false);
        g_own.headlights = !isHigh;
        g_own.highBeams = isLow && !isHigh;
    }
    if (isPressed(Control::FogLights) && hasFogLights(*car.parts))
        g_own.fogLights = !g_own.fogLights.value_or(car.parts->hasHighBeam);
    if (isPressed(Control::Underglow))
        g_own.underglow = !g_own.underglow;
    if (isPressed(Control::Siren))
        g_own.siren = !g_own.siren;
    if (isPressed(Control::SirenSound)) // one sound after the other, and then none
        g_own.sirenSound = static_cast<std::uint8_t>((g_own.sirenSound + 1u) % (car.setup.sirens.size() + 1));
    // These are on for as long as their key is down. A script can switch them meanwhile.
    constexpr std::pair<Control, bool Switches::*> kHeld[] = {{Control::Horn, &Switches::horn}, {Control::Flash, &Switches::flash}};
    static std::array<bool, std::size(kHeld)> s_wasDown{};
    for (std::size_t i = 0; i < std::size(kHeld); ++i)
        if (const bool isDown = pressed.isDown[static_cast<std::size_t>(kHeld[i].first)]; isDown != std::exchange(s_wasDown[i], isDown))
            g_own.*kHeld[i].second = isDown;
}

/// While he pulls the lever, the high beam is lit. The tail lights stay as they are.
void flash(Switches& switches)
{
    switches.taillights = wantedTailLights(switches);
    switches.highBeams = true;
}

void addHorns(const Lit& car, const Frame& camera, const Vec3& cameraVelocity, std::vector<Sounding>& horns)
{
    const std::size_t siren = std::min<std::size_t>(car.switches.sirenSound, car.setup.sirens.size());
    if (!car.switches.horn && siren == 0)
        return;
    constexpr Vec3 kFront{0, 0.2f, 1.6f};
    const Vec3 place = car.parts->frame.toWorld(kFront), way = camera.place - place;
    const float comingCloser = length(way) > 3 ? dot(car.parts->velocity - cameraVelocity, normalized(way, {0, 1, 0})) : 0;
    const auto add = [&](int which, const SoundSetup& sound) {
        horns.push_back({reinterpret_cast<const std::byte*>(car.parts) + which, car.number, sound.file, sound.volume, place, comingCloser});
    };
    if (siren != 0)
        add(0, car.setup.sirens[siren - 1]);
    if (car.switches.horn)
        add(1, {car.switches.siren || siren != 0 ? car.setup.hornWithSiren.value_or(car.setup.horn.file) : car.setup.horn.file, car.setup.horn.volume});
}

/// Somebody else has switched something on or off in his car.
void useNews(Lit& car, const LightNews& news)
{
    constexpr float kApart = 0.15f; // seconds: less than that nobody sees
    car.switches = news.switches;
    if (news.setup != car.signature) { // this PC doesn't know his patterns, only that his siren is on
        car.switches.sequences = news.switches.siren ? ~0u : 0;
        car.switches.rotations = 0;
    }
    if (news.hasUnderglow)
        car.setup.underglow.isThere = true;
    if (std::abs(car.blinking - news.blinking) > kApart)
        car.blinking = news.blinking;
    if (std::abs(std::fmod(car.time, 3600.0f) - news.time) > kApart)
        car.time = news.time;
}

/// A name that the 3D model hasn't got does nothing, and whoever wrote it would look for the reason for a long time.
void tellMissingParts(const blur::CarParts& car, int number, const CarLightSetup& setup)
{
    std::set<std::string> missing;
    const auto look = [&](PartNumbers part) {
        if (partIn(car, part) == nullptr)
            missing.insert(nameOfPart(part));
    };
    for (const Sequence& sequence : setup.sequences)
        std::ranges::for_each(sequence.lamps, look);
    for (const std::vector<PartNumbers>& parts : setup.indicators.instead)
        std::ranges::for_each(parts, look);
    for (const Rotation& rotation : setup.rotations)
        look(rotation.part);
    for (const std::string& name : lightsThatNeedLamp(number)) {
        const std::string lamp = std::format("{} {}", kCabinLight, name);
        if (const std::optional<PartNumbers> numbers = knownNumbersOfOwnPart(lamp); !numbers || partIn(car, *numbers) == nullptr)
            missing.insert(lamp);
    }
    std::string names;
    for (const std::string& name : missing)
        names += (names.empty() ? "" : ", ") + name;
    if (!names.empty())
        warning("Add-on {}: its settings name parts that its 3D model doesn't have: {}.", nameInTree(number), names);
}

/// What the driver hears of his own car: the lever, and the relay of the indicators. From outside it is quieter.
void addClicks(const Lit& car, const Switches& before, bool wasBlinkOn, const Frame& camera, std::vector<Click>& clicks)
{
    constexpr Vec3 kDashboard{0, 0.45f, 0.7f};
    constexpr float kInside = 1.6f, kOutside = 0.7f; // metres from the middle of the car, and how much of it is left there
    const Switches& now = car.switches;
    const Vec3 place = car.parts->frame.toWorld(kDashboard);
    const float share = length(camera.place - car.parts->frame.place) < kInside ? 1 : kOutside;
    const auto add = [&](const SoundSetup& sound) { clicks.push_back({nullptr, car.number, sound.file, sound.volume * share, place, 0}); };
    if (now.signal != before.signal || now.headlights != before.headlights || now.highBeams != before.highBeams || now.fogLights != before.fogLights || now.taillights != before.taillights || now.underglow != before.underglow
        || now.flash != before.flash)
        add(car.setup.lever);
    if (const bool isOn = isBlinkOn(car); isOn != wasBlinkOn)
        add(isOn ? car.setup.indicators.on : car.setup.indicators.off);
}

/// The light of all cars in this picture. What they throw on the road is only worked out for those that are near, and the nearest ones come first: the game
/// has room for 128 such lights, and its own cars need up to 20 of them.
class ShineOfAll {
public:
    explicit ShineOfAll(const Vec3& eye) : m_eye(eye) {}

    void add(const Lit& car)
    {
        const float away = length(car.parts->frame.place - m_eye);
        const bool isNear = away < kFarthest;
        One& one = m_cars.emplace_back(One{car.parts, car.number, away, {}});
        addShineOf(car, isNear, one.shine);
        if (isNear && car.switches.underglow) {
            const std::optional<Colour>& chosen = car.switches.underglowColour ? car.switches.underglowColour : car.setup.underglow.colour;
            addUnderglow(*car.parts, car.setup.underglow, chosen ? *chosen : paintOf(*car.parts), car.switches.underglowStrength.value_or(car.setup.underglow.intensity), one.shine);
        }
        changeHeadlights(*car.parts, car.number, headlightsOf(car));
    }

    void show()
    {
        constexpr std::size_t kMost = 80;
        std::ranges::sort(m_cars, {}, &One::away);
        std::vector<Halo> halos;
        std::vector<const blur::CarParts*> cars;
        std::size_t count = 0;
        for (One& one : m_cars) {
            const float share = std::clamp((kFarthest - one.away) / kFades, 0.0f, 1.0f);
            for (Cookie& cookie : one.shine.cookies)
                cookie.light = cookie.light * share;
            if (count + one.shine.cookies.size() > kMost) {
                one.shine.cookies.clear();
                one.shine.below = 0;
            }
            count += one.shine.cookies.size();
            throwCookies(*one.car, one.number, std::move(one.shine.cookies), one.shine.below * share);
            showLampFlares(*one.car, one.number, std::move(one.shine.flares), std::move(one.shine.withoutFlare));
            halos.insert(halos.end(), one.shine.halos.begin(), one.shine.halos.end());
            cars.push_back(one.car);
        }
        keepCookiesOf(cars);
        keepLampFlaresOf(cars);
        showHalos(std::move(halos));
    }

private:
    static constexpr float kFarthest = 80, kFades = 20; ///< metres

    struct One {
        const blur::CarParts* car;
        int number;
        float away;
        ShineOfCar shine;
    };
    Vec3 m_eye;
    std::vector<One> m_cars;
};

/// Once per picture of a race: which cars there are, and all light that isn't on a lamp itself. `lock`: for g_mutex, still open. It is the caller's, so it
/// opens again after a crash in here.
void updateCars(float seconds, std::unique_lock<std::mutex>& lock)
{
    const blur::RaceCars* const race = blur::raceCars();
    const auto entries = blur::entriesOf(race);
    const int own = blur::ownCarIn(race);
    std::map<const blur::CarParts*, Lit> now;
    int ownNumber = 0;
    const blur::Vehicle* ownVehicle = nullptr;
    Pull ownPull;
    Switches dials;
    readDials(dials);
    const Pressed pressed = takePressed();
    std::vector<Sounding> horns;
    std::vector<Click> clicks;
    const blur::Feed* const feed = blur::firstFeed();
    const Frame camera = feed != nullptr && feed->shown != nullptr ? feed->shown->frame() : Frame{};
    const blur::Vehicle* const followed = feed != nullptr ? blur::vehicleOf(*feed) : nullptr;
    const Vec3 cameraVelocity = followed != nullptr && followed->drawn != nullptr ? blur::partsOf(*followed)->velocity : Vec3{};
    ShineOfAll shine(camera.place);
    lock.lock();
    g_ownNews.reset();
    const bool isWithOthers = g_isTogether && isTalkPossible();
    g_own.underglowStrength = dials.underglowStrength;
    g_own.underglowColour = dials.underglowColour;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const blur::Vehicle* const vehicle = blur::vehicleBehind(entries[i].vehicle);
        const blur::CarParts* const parts = vehicle != nullptr ? blur::partsOf(*vehicle) : nullptr;
        if (parts == nullptr)
            continue;
        const auto known = g_lit.find(parts);
        Lit car = known != g_lit.end() ? std::move(known->second) : Lit{};
        const auto setup = g_setups.find(vehicle->number);
        const std::shared_ptr<const CarLightSetup> written = setup != g_setups.end() ? setup->second : nullptr;
        if (car.parts == nullptr || car.written != written) {
            car.written = written;
            car.setup = written != nullptr ? *written : CarLightSetup{};
            if (car.setup.sequences.empty())
                car.setup.sequences = usualSequences(*parts);
            car.signature = signatureOf(car.setup);
            static std::shared_ptr<const CarLightSetup> s_told;
            if (written != nullptr && static_cast<int>(i) == own && std::exchange(s_told, written) != written)
                tellMissingParts(*parts, vehicle->number, *written);
        }
        car.parts = parts;
        car.number = vehicle->number;
        car.isOwn = static_cast<int>(i) == own;
        const Switches before = car.switches;
        const bool wasBlinkOn = isBlinkOn(car), isSameCar = known != g_lit.end() && car.number == g_ownCar;
        const Pull pull = shiftOf(*vehicle, seconds);
        if (car.isOwn) {
            ownNumber = car.number;
            ownVehicle = vehicle;
            ownPull = pull;
            if (ownNumber != std::exchange(g_ownCar, ownNumber)) {
                g_own = {}; // the dials begin anew as well: updateElectrics()
                g_own.underglow = car.setup.underglow.isOn;
                // From here on the driver alone switches his lights. They begin as the game has them on this track, with the low beam.
                g_own.headlights = parts->hasLowBeam;
                g_own.highBeams = false;
            }
            usePressed(pressed, car);
            if (g_own.signal != car.switches.signal)
                car.blinking = 0;
            readSequences(car.setup, g_own);
            car.switches = g_own;
            if (g_own.flash)
                flash(car.switches);
        } else if (const auto news = isWithOthers ? g_heard.find(numberInRace(i)) : g_heard.end(); news != g_heard.end()) {
            useNews(car, news->second);
            g_heard.erase(news); // it goes on here by itself
        }
        car.blinking += seconds;
        car.time += seconds;
        turnOn(car, seconds);
        if (car.isOwn && isWithOthers)
            g_ownNews = {numberInRace(i), car.switches, car.blinking, car.time, car.signature, car.setup.underglow.isThere.value_or(false)};
        shine.add(car);
        addHorns(car, camera, cameraVelocity, horns);
        if (car.isOwn && isSameCar)
            addClicks(car, before, wasBlinkOn, camera, clicks);
        now.emplace(parts, std::move(car));
    }
    if (std::ranges::any_of(g_lit, [&now](const auto& car) { return !now.contains(car.first); }))
        forgetLooks();
    g_lit = std::move(now);
    std::erase_if(g_beams, [](const auto& beams) { return !g_lit.contains(beams.first); });
    if (g_lit.empty()) {
        g_own.signal = Signal::None;
        forgetDrivers();
    }
    lock.unlock();
    shine.show();
    soundHorns(horns, clicks, camera);
    updateElectrics(ownVehicle, ownPull, seconds);
    if (ownNumber != 0)
        readChangedSettings(ownNumber);
}

/// The game has listened to the network, and says something itself now.
void __fastcall onNetStep(void* race, void* unused, float seconds)
{
    g_netStep(race, unused, seconds);
    const std::lock_guard lock(g_mutex);
    auto work = [seconds] {
        if (!g_isTogether || !isTalkPossible() || g_lit.empty()) {
            g_talk.forget();
            g_heard.clear();
        } else if (g_ownNews && g_ownNews->car != 0) {
            g_talk.tell(*g_ownNews, seconds, [](std::span<const std::byte> message) { sendToOthers(LightTalk::kKind, message); });
        }
    };
    if (Crash crash; !g_isBroken && !runGuarded(work, crash)) {
        g_isBroken = true;
        failure("Telling the others about the lamps went wrong ({}). Indicators stay off until the next start.", crash.describe());
    }
}

bool __fastcall onHearOnce(void* race, void* unused, const blur::NetMessage* message, std::uint32_t kind, const void* from, std::uint32_t sender, void* more)
{
    if (static_cast<std::uint8_t>(kind) != LightTalk::kKind || message == nullptr)
        return g_hearOnce(race, unused, message, kind, from, sender, more);
    const std::lock_guard lock(g_mutex);
    auto work = [message, sender] {
        if (!g_isTogether || !isTalkPossible())
            return;
        if (const std::optional<LightNews> news = g_talk.hear(static_cast<std::uint8_t>(sender), contentOf(*message)); news && news->car != 0)
            g_heard[news->car] = *news;
    };
    if (Crash crash; !runGuarded(work, crash))
        g_isBroken = true;
    return true;
}

void __fastcall onShowCameras(void* cameras, void* unused, float seconds)
{
    g_showCameras(cameras, unused, seconds);
    if (g_isBroken)
        return;
    std::unique_lock lock(g_mutex, std::defer_lock);
    auto work = [seconds, &lock] { updateCars(seconds * blur::speedOfTime(), lock); };
    if (Crash crash; !runGuarded(work, crash)) {
        g_isBroken = true;
        failure("The lamps of the cars went wrong ({}). Indicators stay off until the next start.", crash.describe());
    }
}

} // namespace

void rememberCarLights(int car, CarLightSetup setup)
{
    const std::lock_guard lock(g_mutex);
    g_setups[car] = std::make_shared<const CarLightSetup>(std::move(setup));
    forgetSoundsOf(car);
    forgetCookiePictures(car);
}

Switches ownSwitches()
{
    const std::lock_guard lock(g_mutex);
    return g_own;
}

void setOwnSwitches(const Switches& switches)
{
    const std::lock_guard lock(g_mutex);
    g_own = switches;
}

int switchInCar(std::string_view what, Switch how)
{
    const std::lock_guard lock(g_mutex);
    const auto own = std::ranges::find_if(g_lit, [](const auto& car) { return car.second.isOwn; });
    if (own == g_lit.end())
        return -1;
    const auto is = [what](std::string_view name) { return compareNoCase(what, name) == 0; };
    const auto after = [how](bool isOn) { return how == Switch::Ask ? isOn : how == Switch::Other ? !isOn : how == Switch::On; };
    constexpr std::pair<std::string_view, Signal> kSignals[] = {{"left", Signal::Left}, {"right", Signal::Right}, {"hazard", Signal::Hazard}};
    for (const auto& [name, signal] : kSignals) {
        if (!is(name))
            continue;
        const bool isOn = after(g_own.signal == signal);
        if (isOn || g_own.signal == signal)
            g_own.signal = isOn ? signal : Signal::None;
        return isOn ? 1 : 0;
    }
    constexpr std::pair<std::string_view, bool Switches::*> kSwitches[] = {{"underglow", &Switches::underglow}, {"siren", &Switches::siren}, {"horn", &Switches::horn}, {"flash", &Switches::flash}};
    for (const auto& [name, which] : kSwitches)
        if (is(name))
            return (g_own.*which = after(g_own.*which)) ? 1 : 0;
    const blur::CarParts& car = *own->second.parts;
    const std::tuple<std::string_view, std::optional<bool>&, bool> beams[] = {
        {"headlights", g_own.headlights, car.hasLowBeam},
        {"high beams", g_own.highBeams, false},
        {"fog lights", g_own.fogLights, car.hasHighBeam},
        {"taillights", g_own.taillights, car.hasTailLights}};
    for (const auto& [name, wanted, isNow] : beams) {
        if (!is(name))
            continue;
        const bool isOn = after(wanted.value_or(isNow));
        if (how == Switch::Ask)
            return isOn || (g_own.flash && name == "high beams") ? 1 : 0;
        wanted = isOn;
        if (!isOn && name == "headlights") // otherwise the high beam would keep them on
            g_own.highBeams = false;
        return isOn ? 1 : 0;
    }
    return -1;
}

std::optional<int> soundOfSiren(std::optional<int> wanted)
{
    const std::lock_guard lock(g_mutex);
    const auto own = std::ranges::find_if(g_lit, [](const auto& car) { return car.second.isOwn; });
    const int count = own != g_lit.end() ? static_cast<int>(own->second.setup.sirens.size()) : 0;
    if (count == 0)
        return std::nullopt;
    g_own.sirenSound = static_cast<std::uint8_t>(std::clamp(wanted.value_or(g_own.sirenSound), 0, count));
    return g_own.sirenSound;
}

bool isLampOfDriver(const blur::Part& part)
{
    const std::byte* const parts = reinterpret_cast<const std::byte*>(&part) - offsetof(blur::CarParts, parts) - part.kind * sizeof(blur::PartsOfKind) - part.place * sizeof(blur::Part);
    const std::lock_guard lock(g_mutex);
    const auto car = g_isBroken ? g_lit.end() : g_lit.find(reinterpret_cast<const blur::CarParts*>(parts));
    return car != g_lit.end() && car->second.isOwn;
}

std::vector<bool> ownSirenLamps()
{
    const std::lock_guard lock(g_mutex);
    const auto own = std::ranges::find_if(g_lit, [](const auto& car) { return car.second.isOwn; });
    if (own == g_lit.end())
        return {};
    const Lit& car = own->second;
    std::vector<bool> lit;
    for (std::size_t i = 0; i < car.setup.sequences.size(); ++i)
        lit.push_back((car.switches.sequences >> i & 1) != 0 && isLitIn(car.setup.sequences[i], car.time));
    return lit;
}

Blink ownBlink()
{
    const std::lock_guard lock(g_mutex);
    const auto own = std::ranges::find_if(g_lit, [](const auto& car) { return car.second.isOwn; });
    if (own == g_lit.end() || !isBlinkOn(own->second))
        return {};
    const Signal signal = own->second.switches.signal;
    return {signal != Signal::Right, signal != Signal::Left};
}

std::vector<std::pair<std::string, Value>> ownDials()
{
    const std::lock_guard lock(g_mutex);
    const auto setup = g_setups.find(g_ownCar);
    const UnderglowSetup used = setup != g_setups.end() ? setup->second->underglow : UnderglowSetup{};
    return {{"underglow_strength", used.intensity}, {"underglow_colour", used.colour ? textOf(*used.colour) : std::string("Paint")}};
}

bool hookCarLights(bool isTogether)
{
    g_isTogether = isTogether;
    return hook(blur::address::kLookOfPart, &onLookOfPart, g_lookOfPart) && hook(blur::address::kReadyCar, &onReadyCar, g_readyCar) && hook(blur::address::kThrowLight, &onThrowLight, g_throwLight)
        && hook(blur::address::kShowCameras, &onShowCameras, g_showCameras) && hook(blur::address::kNetStep, &onNetStep, g_netStep)
        && hook(blur::address::kHearOnce, &onHearOnce, g_hearOnce);
}

} // namespace addon
