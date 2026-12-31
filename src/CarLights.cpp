#include "CarLights.hpp"

#include "Controls.hpp"
#include "Electrics.hpp"
#include "Glow.hpp"
#include "Horns.hpp"
#include "LightTalk.hpp"
#include "Guard.hpp"
#include "Hook.hpp"
#include "Log.hpp"
#include "NetTalk.hpp"
#include "OwnSettings.hpp"
#include "Sections.hpp"
#include "Text.hpp"
#include "game/Cars.hpp"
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
#include <tuple>
#include <utility>
#include <vector>

namespace addon {
namespace {

enum LampKind : int { kHeadLight = 26, kRearLight = 27, kFogLight = 28, kBrakeLight = 29, kSignalLight = 32, kRearAndBrakeLight = 33 };

struct Side {
    bool isLeft, isRight;
};
Side sideOf(int place)
{
    constexpr int kLeft[] = {1, 3, 5, 11, 14}, kRight[] = {2, 4, 6, 12, 15};
    return {std::ranges::find(kLeft, place) != std::end(kLeft), std::ranges::find(kRight, place) != std::end(kRight)};
}

/// A car of the race.
struct Lit {
    const blur::CarParts* parts = nullptr;
    int number = 0;
    bool isOwn = false; ///< the player's on this PC
    Switches switches;
    std::shared_ptr<const CarLightSetup> written; ///< what its .ini file says. Null: it has none
    CarLightSetup setup;                          ///< ... with what the plugin adds
    std::uint32_t signature = 0;                  ///< of that
    bool hasHighBeams = false, hasFogLights = false; ///< the game has one group for both
    bool isHighBeamOn = false, isFogLightOn = false;
    float blinking = 0; ///< seconds since its indicators have begun
    float time = 0;     ///< seconds
    std::vector<const blur::Part*> changed; ///< lamps that aren't as the game has them
    /// A part that goes round.
    struct Turning {
        Frame shut;
        float degrees = 0;
    };
    std::map<const blur::Part*, Turning> turning;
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
void(__fastcall* g_showCameras)(void*, void*, float) = nullptr;
void(__fastcall* g_netStep)(void*, void*, float) = nullptr;
bool(__fastcall* g_hearOnce)(void*, void*, const blur::NetMessage*, std::uint32_t, const void*, std::uint32_t, void*) = nullptr;

/// How a lamp looks in the game's data.
struct LampLook {
    int kind = blur::Lamp::kLamp;
    float colour[3]{1, 1, 1};
    float strength = 0; ///< it stays dark until this plugin switches it on
};
const LampLook g_darkLamp;

/// The game's own indicators are no lamps: it only draws their glass. Neither are parts with names that it doesn't know.
int __fastcall onLookOfPart(void* looks, void* unused, void* own, void* usual, int kind, int place)
{
    if (kind == kSignalLight || isOwnLamp({kind, place}))
        return static_cast<int>(reinterpret_cast<std::uintptr_t>(&g_darkLamp));
    return g_lookOfPart(looks, unused, own, usual, kind, place);
}

const blur::Part* partIn(const blur::CarParts& car, PartNumbers part)
{
    const blur::Part& found = car.parts[part.kind].places[part.place];
    return found.element != nullptr ? &found : nullptr;
}

/// Its middle in the car, and in the world.
Vec3 middleOf(const blur::Part& part) { return part.mesh != nullptr ? (part.element->low + part.element->high) * 0.5f : Vec3{}; }
Vec3 placeOf(const blur::Part& part) { return part.shown.toWorld(middleOf(part)); }

bool isLamp(const blur::Part& part) { return part.lamp != nullptr && part.lamp->kind == blur::Lamp::kLamp; }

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
        if (part != nullptr && std::ranges::none_of(found, [part](const Blinking& one) { return one.part == part; }))
        {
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
        for (const PartNumbers& part : setup.instead[place]) {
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
    const float perSecond = car.setup.perMinute / 60, turn = car.blinking * perSecond, now = turn - std::floor(turn);
    return car.switches.signal != Signal::None && now < kShare && now >= std::min(static_cast<float>(number - 1) * car.setup.step * perSecond, kShare * 0.8f);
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
    if (part.element == nullptr || !isLamp(part))
        return;
    part.lamp->lit = blur::howFarIsOn(part).value_or(0);
    if (isOwnLamp({part.kind, part.place}))
        blur::handToShaders(*part.lamp);
}

/// A lamp with a number goes on and off with those of its kind that have none, and is as bright.
void lightNumbered(Lit& car)
{
    constexpr int kRunningLight = 31;
    for (const NumberedLamp& lamp : numberedLamps()) {
        const blur::Part* const part = lamp.kind != kSignalLight ? partIn(*car.parts, lamp.part) : nullptr;
        if (part == nullptr || !isLamp(*part))
            continue;
        light(car, *part, lamp.kind == kRunningLight ? 1 : blur::howFarIsOn(*car.parts, lamp.kind).value_or(0));
        const blur::Part* const usual = partIn(*car.parts, {lamp.kind, lamp.place});
        if (usual != nullptr && isLamp(*usual) && usual->lamp->strength > 0) {
            part->lamp->strength = usual->lamp->strength;
            blur::handToShaders(*part->lamp);
        }
    }
}

/// Whether the .ini file of the car counts a lamp to its high beam. A name without a number there means all lamps in that place.
bool isHighBeam(const CarLightSetup& setup, PartNumbers part, int kind, int place)
{
    return std::ranges::any_of(setup.highBeams, [&](PartNumbers one) { return one == part || one == PartNumbers{kind, place}; });
}

struct BeamLamp {
    const blur::Part* part;
    int kind; ///< of the game's: headlight, fog light
    bool isHighBeam;
};
/// All lamps for the high beam and the fog.
std::vector<BeamLamp> beamsAndFogLightsOf(const Lit& car)
{
    std::vector<BeamLamp> found;
    const auto add = [&](PartNumbers numbers, int kind, int place) {
        const blur::Part* const part = partIn(*car.parts, numbers);
        const bool isBeam = isHighBeam(car.setup, numbers, kind, place);
        if (part != nullptr && isLamp(*part) && (isBeam || kind == kFogLight) && std::ranges::none_of(found, [part](const BeamLamp& one) { return one.part == part; }))
            found.push_back({part, kind, isBeam});
    };
    for (int place = 0; place < blur::kPlaces; ++place)
        add({kFogLight, place}, kFogLight, place);
    for (const NumberedLamp& lamp : numberedLamps())
        add(lamp.part, lamp.kind, lamp.place);
    for (const PartNumbers& part : car.setup.highBeams)
        add(part, part.kind, part.place);
    return found;
}

/// The game switches high beams and fog lights together, so those that should be dark meanwhile are switched off one by one.
void lightBeams(Lit& car)
{
    for (const auto& [part, kind, isBeam] : beamsAndFogLightsOf(car)) {
        const bool isOn = isBeam ? car.isHighBeamOn : car.isFogLightOn;
        if (!isOn)
            light(car, *part, 0);
        else if (blur::howFarIsOn(*car.parts, kind).value_or(0) == 0) // a high beam that isn't a fog light of the game
            light(car, *part, 1);
    }
}

/// All lamps of a car, right after the game has switched them.
void lightCar(Lit& car)
{
    const std::vector<const blur::Part*> before = std::exchange(car.changed, {});
    if (car.switches.taillights) // the game only looks at these when somebody brakes
        for (const blur::Part& part : car.parts->parts[kRearAndBrakeLight].places)
            giveBack(part);
    lightNumbered(car);
    lightBeams(car);
    const bool isOn = isBlinkOn(car);
    for (const bool isLeft : {true, false}) {
        const Signal own = isLeft ? Signal::Left : Signal::Right;
        if (car.switches.signal != own && car.switches.signal != Signal::Hazard)
            continue;
        for (const auto& [part, borrowed, place, number] : blinkingIn(*car.parts, car.setup, isLeft)) {
            if (!isLamp(*part))
                continue;
            const float usual = borrowed != 0 ? blur::howFarIsOn(*car.parts, borrowed).value_or(0) : 0;
            const float bright = borrowed == 0 ? 1 : usual > 0 ? usual + car.setup.dim * 0.5f : car.setup.dim;
            light(car, *part, isBlinkOn(car, number) ? bright : 0.0f);
        }
    }
    const std::optional<PartNumbers> hazardButton = knownNumbersOfOwnPart("HazardButton");
    constexpr float kFaint = 0.25f; // so one finds the button at night
    if (hazardButton)
        if (const blur::Part* const button = partIn(*car.parts, *hazardButton); button != nullptr && isLamp(*button))
            light(car, *button, car.switches.signal == Signal::Hazard && isOn ? 1.0f : kFaint);
    for (std::size_t i = 0; i < car.setup.sequences.size(); ++i) {
        const Sequence& sequence = car.setup.sequences[i];
        if ((car.switches.sequences >> i & 1) == 0)
            continue;
        for (const PartNumbers& numbers : sequence.lamps)
            if (const blur::Part* const part = partIn(*car.parts, numbers); part != nullptr && isLamp(*part))
                light(car, *part, isLitIn(sequence, car.time) ? sequence.brightness : 0);
    }
    for (const blur::Part* const part : before)
        if (std::ranges::find(car.changed, part) == car.changed.end())
            giveBack(*part);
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
        const Vec3 point = rotation.point.value_or(part->element->seat.toWorld(middleOf(*part)));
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

/// What the game's one switch for the high beam and the fog lights has to be, and what each of the two is.
std::optional<bool> wantedOfBoth(Lit& car, bool isNow, const Beam& last)
{
    const bool ofGame = isNow != last.shown ? isNow : last.ofGame;
    const auto all = beamsAndFogLightsOf(car);
    car.hasHighBeams = std::ranges::any_of(all, &BeamLamp::isHighBeam);
    car.hasFogLights = !std::ranges::all_of(all, &BeamLamp::isHighBeam);
    car.isHighBeamOn = car.hasHighBeams && car.switches.highBeams.value_or(ofGame);
    car.isFogLightOn = car.hasFogLights && car.switches.fogLights.value_or(ofGame);
    if (!car.switches.highBeams && !car.switches.fogLights)
        return std::nullopt;
    return car.isHighBeamOn || car.isFogLightOn;
}

void __fastcall onReadyCar(blur::CarParts* car, void* unused)
{
    auto before = [car] {
        const std::lock_guard lock(g_mutex);
        if (const auto lit = g_lit.find(car); lit != g_lit.end()) {
            Beams& beams = g_beams.try_emplace(car, Beams{Beam(car->hasLowBeam), Beam(car->hasHighBeam), Beam(car->hasTailLights)}).first->second;
            switchBeam(car->hasLowBeam, beams.low, lit->second.switches.headlights);
            switchBeam(car->hasHighBeam, beams.high, wantedOfBoth(lit->second, car->hasHighBeam, beams.high));
            switchBeam(car->hasTailLights, beams.tail, lit->second.switches.taillights);
            turnParts(lit->second);
        }
    };
    auto after = [car] {
        const std::lock_guard lock(g_mutex);
        if (const auto lit = g_lit.find(car); lit != g_lit.end())
            lightCar(lit->second);
    };
    Crash crash;
    if (!g_isBroken && !runGuarded(before, crash))
        g_isBroken = true;
    g_readyCar(car, unused);
    if (!g_isBroken && !runGuarded(after, crash))
        g_isBroken = true;
    static bool s_isTold = false;
    if (g_isBroken && !std::exchange(s_isTold, true))
        failure("The lamps of the cars went wrong ({}). Indicators stay off until the next start.", crash.describe());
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

/// The colour a car is painted in, as bright as a lamp.
std::array<float, 3> paintOf(const blur::CarParts& car)
{
    constexpr int kPaint = 1; // of Lamp::kind
    struct Paint {
        std::byte unknown00[0x18];
        float colour[3];
    };
    std::array<float, 3> colour{1, 1, 1};
    for (const blur::PartsOfKind& kind : car.parts)
        for (const blur::Part& part : kind.places)
            if (part.element != nullptr && part.lamp != nullptr && part.lamp->kind == kPaint) {
                std::ranges::copy(reinterpret_cast<const Paint*>(part.lamp)->colour, colour.begin());
                const float most = std::max({colour[0], colour[1], colour[2], 0.02f});
                for (float& one : colour)
                    one = std::clamp(one / most, 0.0f, 1.0f);
                return colour;
            }
    return colour;
}

/// The four sides of a car, from the panels of its body: how far to the side, to the back and to the front.
struct Body {
    float side = 0.8f, back = -2, front = 2;
};
Body bodyOf(const blur::CarParts& car)
{
    constexpr int kPanels[] = {9, 10, 11, 13, kHeadLight, kRearLight, kBrakeLight}; // bonnet, boot, doors, bumpers
    Body body{0, 0, 0};
    for (const int kind : kPanels)
        for (const blur::Part& part : car.parts[kind].places) {
            if (part.element == nullptr || part.mesh == nullptr)
                continue;
            const Vec3 low = part.element->seat.place + part.element->low, high = part.element->seat.place + part.element->high;
            body = {std::max({body.side, -low.x, high.x}), std::min(body.back, low.z), std::max(body.front, high.z)};
        }
    return body.front - body.back > 1 && body.side > 0.3f ? body : Body{};
}

/// The road below a car, seen from there: how high it is where each tyre touches it. The body leans on its springs, thus left and right differ.
struct Road {
    struct Axle {
        float forward, left = -0.35f, right = -0.35f;
    };
    Axle front{1.3f}, back{-1.3f};
    float side = 0.8f;  ///< how far from the middle the tyres are
    float tyre = 0.35f; ///< how big one is, from its middle

    float at(float toTheRight, float forward) const
    {
        const float share = (toTheRight / side + 1) / 2, before = std::lerp(back.left, back.right, share);
        return before + (std::lerp(front.left, front.right, share) - before) * (forward - back.forward) / (front.forward - back.forward);
    }
};
Road roadBelow(const blur::CarParts& car)
{
    constexpr int kTyre = 2;
    const Frame& frame = car.frame;
    Road road;
    float inside = 10; // how far to the side the tyres begin
    const auto touches = [&](int left, int right, Road::Axle& axle) {
        const blur::Part *const one = partIn(car, {kTyre, left}), *const other = partIn(car, {kTyre, right});
        if (one == nullptr || other == nullptr)
            return;
        const Vec3 size = one->element->high - one->element->low;
        road.tyre = size.y / 2;
        road.side = length(other->shown.place - one->shown.place) / 2;
        axle.forward = dot((one->shown.place + other->shown.place) * 0.5f - frame.place, frame.forward);
        axle.left = dot(one->shown.place - frame.place, frame.up) - road.tyre;
        axle.right = dot(other->shown.place - frame.place, frame.up) - road.tyre;
        inside = std::min(inside, road.side - size.x / 2);
    };
    touches(1, 2, road.front);
    touches(3, 4, road.back);
    return road.front.forward - road.back.forward > 4 * road.tyre && inside > 0.3f && inside < 2 ? road : Road{};
}

void addUnderglow(const Lit& car, Glow& glow)
{
    constexpr float kAboveRoad = 0.03f, kInside = 0.3f, kBelowFront = 0.5f, kBelowBack = 0.45f; // metres
    constexpr float kFades = 1.25f; // the ends of a strip are too faint to be seen, so one that should look as wide as the car is longer
    constexpr float kUsual = 0.65f; // how bright
    const Road road = roadBelow(*car.parts);
    constexpr std::string_view kNames[] = {"Underglow Front", "Underglow Back", "Underglow Left", "Underglow Right"};
    const Frame& frame = car.parts->frame;
    const Body body = bodyOf(*car.parts);
    const float wide = body.side - kInside, middleOfAll = (road.front.forward + road.back.forward) / 2;
    const float leans = (road.at(1, middleOfAll) - road.at(-1, middleOfAll)) / 2, climbs = (road.at(0, 1) - road.at(0, -1)) / 2;
    const Vec3 up = normalized(frame.up - frame.right * leans - frame.forward * climbs, frame.up);
    const std::optional<std::array<float, 3>>& chosen = car.switches.underglowColour ? car.switches.underglowColour : car.setup.underglow;
    const std::array<float, 3> colour = chosen ? *chosen : paintOf(*car.parts);
    const float strength = car.switches.underglowStrength.value_or(car.setup.underglowStrength) * kUsual;
    if (strength <= 0)
        return;
    std::vector<Pool> own, usual;
    for (std::size_t i = 0; i < std::size(kNames); ++i) {
        const bool isAcross = i < 2; // at the front and at the back
        const float side = i == 2 ? -1.0f : 1.0f;
        const auto add = [&](std::vector<Pool>& pools, Vec3 middle, float half) {
            const Vec3 way = isAcross ? Vec3{half, 0, 0} : Vec3{0, 0, half};
            Vec3 from = middle - way, to = middle + way;
            from.y = road.at(from.x, from.z) + kAboveRoad;
            to.y = road.at(to.x, to.z) + kAboveRoad;
            pools.push_back({frame.toWorld(from), frame.toWorld(to), up, colour, car.setup.underglowReach, strength});
        };
        // Four lights with dark places at the wheels: the sides shine between the tyres, front and back along the bumpers.
        const float room = isAcross ? body.side * kFades : (road.front.forward - road.back.forward) / 2 - road.tyre;
        const float half = room * car.setup.underglowLength;
        add(usual, isAcross ? Vec3{0, 0, i == 0 ? body.front - kBelowFront : body.back + kBelowBack} : Vec3{side * wide, 0, middleOfAll}, half);
        const std::optional<PartNumbers> numbers = knownNumbersOfOwnPart(kNames[i]);
        const blur::Part* const part = numbers ? partIn(*car.parts, *numbers) : nullptr;
        if (part == nullptr)
            continue;
        const Vec3 size = part->element->high - part->element->low;
        constexpr float kSmallest = 0.2f; // metres. An empty point has no size
        const float wideOrLong = isAcross ? size.x : size.z;
        add(own, part->element->seat.toWorld(middleOf(*part)), wideOrLong > kSmallest ? wideOrLong / 2 : half);
    }
    if (own.empty() && car.setup.hasUnderglow)
        own = std::move(usual);
    glow.pools.insert(glow.pools.end(), own.begin(), own.end());
}

void addHalosOfSirens(const Lit& car, Glow& glow)
{
    for (std::size_t i = 0; i < car.setup.sequences.size(); ++i) {
        const Sequence& sequence = car.setup.sequences[i];
        if ((car.switches.sequences >> i & 1) == 0 || !sequence.colour || sequence.halo <= 0 || !isLitIn(sequence, car.time))
            continue;
        for (const PartNumbers& numbers : sequence.lamps) {
            const blur::Part* const part = partIn(*car.parts, numbers);
            if (part == nullptr || part->isGone)
                continue;
            // A lamp that goes round shines to where its front points. Another one with a name of our own shines to all sides.
            const Vec3 facing = car.turning.contains(part) ? part->shown.forward : isOwnLamp(numbers) ? Vec3{} : facingOf(numbers.place, car.parts->frame);
            glow.halos.push_back({placeOf(*part), facing, *sequence.colour, sequence.halo, std::min(sequence.brightness, 2.0f)});
        }
    }
}

void addHalos(const Lit& car, Glow& glow)
{
    if (!isBlinkOn(car))
        return;
    constexpr float kHalo = 0.7f; // how bright
    for (const bool isLeft : {true, false}) {
        if (car.switches.signal != (isLeft ? Signal::Left : Signal::Right) && car.switches.signal != Signal::Hazard)
            continue;
        for (const auto& [part, borrowed, place, number] : blinkingIn(*car.parts, car.setup, isLeft)) {
            const bool isFront = place == 1 || place == 2, isRear = place == 3 || place == 4 || place == 14 || place == 15;
            const float size = isFront ? car.setup.haloFront : isRear ? car.setup.haloRear : car.setup.haloSide;
            if (borrowed == 0 && !part->isGone && size > 0 && isBlinkOn(car, number)) // the others have the game's own
                glow.halos.push_back({placeOf(*part), facingOf(place, car.parts->frame), car.setup.haloColour, size, kHalo});
        }
    }
}

/// Lamps for a siren in a car whose .ini file has none: those called Siren 1, Siren 2 and so on, one side after the other; or else its headlights.
std::vector<Sequence> usualSequences(const blur::CarParts& car)
{
    constexpr int kMostSirens = 12;
    Sequence one{.name = "1", .pattern = {true, false, true, false, false, false, false, false}, .colour = std::array<float, 3>{1, 0.02f, 0.02f}};
    Sequence other{.name = "2", .pattern = {false, false, false, false, true, false, true, false}, .colour = std::array<float, 3>{0.05f, 0.15f, 1}};
    for (int i = 1; i <= kMostSirens; ++i)
        if (const auto numbers = knownNumbersOfOwnPart(std::format("Siren {}", i)); numbers && partIn(car, *numbers) != nullptr)
            (i % 2 == 1 ? one : other).lamps.push_back(*numbers);
    if (one.lamps.empty() && other.lamps.empty()) {
        one.colour.reset();
        other.colour.reset();
        for (int place = 1; place < blur::kPlaces; ++place)
            if (const PartNumbers numbers{kHeadLight, place}; partIn(car, numbers) != nullptr && (sideOf(place).isLeft || sideOf(place).isRight))
                (sideOf(place).isLeft ? one : other).lamps.push_back(numbers);
    }
    return {one, other};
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
    if (isPressed(Control::Headlights)) { // low beam, high beam with it, off
        const bool isLow = g_own.headlights.value_or(car.parts->hasLowBeam), isHigh = car.hasHighBeams && g_own.highBeams.value_or(car.isHighBeamOn);
        g_own.headlights = !isHigh && (!isLow || car.hasHighBeams);
        g_own.highBeams = !isHigh && isLow && car.hasHighBeams;
    }
    if (isPressed(Control::FogLights) && car.hasFogLights)
        g_own.fogLights = !g_own.fogLights.value_or(car.isFogLightOn);
    if (isPressed(Control::Underglow))
        g_own.underglow = !g_own.underglow;
    if (isPressed(Control::Siren))
        g_own.siren = !g_own.siren;
    static bool s_isDown = false;
    if (pressed.hornIsDown != s_isDown)
        g_own.horn = s_isDown = pressed.hornIsDown;
}

void addHorns(const Lit& car, const Frame& camera, const Vec3& cameraVelocity, std::vector<Sounding>& horns)
{
    if (!car.switches.horn && !car.switches.siren)
        return;
    constexpr Vec3 kFront{0, 0.2f, 1.6f};
    const Vec3 place = car.parts->frame.toWorld(kFront), way = camera.place - place;
    const float comingCloser = length(way) > 3 ? dot(car.parts->velocity - cameraVelocity, normalized(way, {0, 1, 0})) : 0;
    const auto add = [&](int which, const SoundSetup& sound) {
        horns.push_back({reinterpret_cast<const std::byte*>(car.parts) + which, car.number, sound.file, sound.volume, place, comingCloser});
    };
    if (car.switches.siren)
        add(0, car.setup.siren);
    if (car.switches.horn)
        add(1, car.switches.siren ? car.setup.policeHorn : car.setup.horn);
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
        car.setup.hasUnderglow = true;
    if (std::abs(car.blinking - news.blinking) > kApart)
        car.blinking = news.blinking;
    if (std::abs(std::fmod(car.time, 3600.0f) - news.time) > kApart)
        car.time = news.time;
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
    if (now.signal != before.signal || now.headlights != before.headlights || now.highBeams != before.highBeams || now.fogLights != before.fogLights || now.taillights != before.taillights || now.underglow != before.underglow)
        add(car.setup.lever);
    if (const bool isOn = isBlinkOn(car); isOn != wasBlinkOn)
        add(isOn ? car.setup.tick : car.setup.tock);
}

/// Once per picture of a race: which cars there are, and all light that isn't on a lamp itself.
void updateCars(float seconds)
{
    const blur::RaceCars* const race = blur::raceCars();
    const auto entries = blur::entriesOf(race);
    const int own = blur::ownCarIn(race);
    std::map<const blur::CarParts*, Lit> now;
    Glow glow;
    int ownNumber = 0;
    const blur::Vehicle* ownVehicle = nullptr;
    Switches dials;
    readDials(dials);
    const Pressed pressed = takePressed();
    std::vector<Sounding> horns;
    std::vector<Click> clicks;
    const blur::Feed* const feed = blur::firstFeed();
    const Frame camera = feed != nullptr && feed->shown != nullptr ? feed->shown->frame() : Frame{};
    const blur::Vehicle* const followed = feed != nullptr ? blur::vehicleOf(*feed) : nullptr;
    const Vec3 cameraVelocity = followed != nullptr && followed->drawn != nullptr ? blur::partsOf(*followed)->velocity : Vec3{};
    {
        const std::lock_guard lock(g_mutex);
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
            }
            car.parts = parts;
            car.number = vehicle->number;
            car.isOwn = static_cast<int>(i) == own;
            const Switches before = car.switches;
            const bool wasBlinkOn = isBlinkOn(car), isSameCar = known != g_lit.end() && car.number == g_ownCar;
            if (car.isOwn) {
                ownNumber = car.number;
                ownVehicle = vehicle;
                if (ownNumber != std::exchange(g_ownCar, ownNumber)) {
                    g_own = {}; // the dials begin anew as well: updateElectrics()
                    g_own.underglow = car.setup.isUnderglowOn;
                }
                usePressed(pressed, car);
                if (g_own.signal != car.switches.signal)
                    car.blinking = 0;
                readSequences(car.setup, g_own);
                car.switches = g_own;
            } else if (const auto news = isWithOthers ? g_heard.find(numberInRace(i)) : g_heard.end(); news != g_heard.end()) {
                useNews(car, news->second);
                g_heard.erase(news); // it goes on here by itself
            }
            car.blinking += seconds;
            car.time += seconds;
            turnOn(car, seconds);
            if (car.isOwn && isWithOthers)
                g_ownNews = {numberInRace(i), car.switches, car.blinking, car.time, car.signature, car.setup.hasUnderglow};
            if (car.switches.underglow)
                addUnderglow(car, glow);
            addHalos(car, glow);
            addHalosOfSirens(car, glow);
            addHorns(car, camera, cameraVelocity, horns);
            if (car.isOwn && isSameCar)
                addClicks(car, before, wasBlinkOn, camera, clicks);
            now.emplace(parts, std::move(car));
        }
        g_lit = std::move(now);
        std::erase_if(g_beams, [](const auto& beams) { return !g_lit.contains(beams.first); });
        if (g_lit.empty())
            g_own.signal = Signal::None;
    }
    showGlow(std::move(glow));
    soundHorns(horns, clicks, camera);
    updateElectrics(ownVehicle, seconds);
    if (ownNumber != 0)
        readChangedSettings(ownNumber);
}

/// The game has listened to the network, and says something itself now.
void __fastcall onNetStep(void* race, void* unused, float seconds)
{
    g_netStep(race, unused, seconds);
    auto work = [seconds] {
        const std::lock_guard lock(g_mutex);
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
    auto work = [message, sender] {
        const std::lock_guard lock(g_mutex);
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
    auto work = [seconds] { updateCars(seconds * blur::speedOfTime()); };
    if (Crash crash; !runGuarded(work, crash)) {
        g_isBroken = true;
        failure("The lamps of the cars went wrong ({}). Indicators stay off until the next start.", crash.describe());
    }
}

} // namespace

void rememberCarLights(int car, std::string_view ini)
{
    auto setup = std::make_shared<const CarLightSetup>(carLightsIn(ini, [car](const std::string& problem) { warning("BlurAddOns.ini of car {}: {}.", car, problem); }));
    const std::lock_guard lock(g_mutex);
    g_setups[car] = std::move(setup);
    forgetSoundsOf(car);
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
    constexpr std::pair<std::string_view, bool Switches::*> kSwitches[] = {{"underglow", &Switches::underglow}, {"siren", &Switches::siren}, {"horn", &Switches::horn}};
    for (const auto& [name, which] : kSwitches)
        if (is(name))
            return (g_own.*which = after(g_own.*which)) ? 1 : 0;
    const blur::CarParts& car = *own->second.parts;
    const std::tuple<std::string_view, std::optional<bool>&, bool> beams[] = {
        {"headlights", g_own.headlights, car.hasLowBeam},
        {"high beams", g_own.highBeams, own->second.isHighBeamOn},
        {"fog lights", g_own.fogLights, own->second.isFogLightOn},
        {"taillights", g_own.taillights, car.hasTailLights}};
    for (const auto& [name, wanted, isNow] : beams) {
        if (!is(name))
            continue;
        const bool isOn = after(wanted.value_or(isNow));
        if (how != Switch::Ask)
            wanted = isOn;
        return isOn ? 1 : 0;
    }
    return -1;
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
    const CarLightSetup used = setup != g_setups.end() ? *setup->second : CarLightSetup{};
    std::string colour = "Paint";
    if (used.underglow) {
        const auto part = [&](int i) { return static_cast<int>(std::lround((*used.underglow)[static_cast<std::size_t>(i)] * 255)); };
        colour = std::format("{:02X}{:02X}{:02X}", part(0), part(1), part(2));
    }
    return {{"underglow_strength", used.underglowStrength}, {"underglow_colour", std::move(colour)}};
}

bool hookCarLights(bool isTogether)
{
    g_isTogether = isTogether;
    return hook(blur::address::kLookOfPart, &onLookOfPart, g_lookOfPart) && hook(blur::address::kReadyCar, &onReadyCar, g_readyCar)
        && hook(blur::address::kShowCameras, &onShowCameras, g_showCameras) && hook(blur::address::kNetStep, &onNetStep, g_netStep)
        && hook(blur::address::kHearOnce, &onHearOnce, g_hearOnce);
}

} // namespace addon
