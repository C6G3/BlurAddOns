#include "Shine.hpp"

#include "PartNames.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <map>
#include <optional>
#include <string_view>
#include <tuple>
#include <utility>

namespace addon {
namespace {

/// The colours that people see are not how much light there is: half as much on a web page is a quarter of the light.
Colour lightOf(const Colour& seen) { return {seen[0] * seen[0], seen[1] * seen[1], seen[2] * seen[2]}; }
Colour seenOf(const Colour& light) { return {std::sqrt(light[0]), std::sqrt(light[1]), std::sqrt(light[2])}; }

// The car ------------------------------------------------------------------------------------------------

/// The four sides of a car, from the panels of its body: how far to the side, to the back and to the front.
struct Body {
    float side = 0.8f, back = -2, front = 2;
};
Body bodyOf(const blur::CarParts& car)
{
    Body body{0, 0, 0};
    for (const int kind : {9, 10, 11, 13, 26, 27, 29}) // bonnet, boot, doors, bumpers, and the lamps at both ends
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
    /// Away from the road, seen from the car.
    Vec3 up() const
    {
        const float middle = (front.forward + back.forward) / 2, leans = (at(1, middle) - at(-1, middle)) / 2, climbs = (at(0, 1) - at(0, -1)) / 2;
        return normalized({-leans, 1, -climbs}, {0, 1, 0});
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

/// Something that looks that way, with its right to this side as far as that goes.
Frame looking(const Vec3& place, const Vec3& forward, const Vec3& right)
{
    const Vec3 up = normalized(cross(forward, right), {0, 1, 0});
    return {normalized(cross(up, forward), {1, 0, 0}), up, forward, place};
}

// Flares -------------------------------------------------------------------------------------------------

/// What one sees when one looks into a lamp. `light`: how much there is.
void addFlare(const blur::CarParts& car, const ShiningLamp& lamp, float light, ShineOfCar& all)
{
    constexpr float kGlow = 0.7f; // how bright the glow is around a lamp that is as bright as one gets
    const FlareSetup& flare = *lamp.flare;
    const Vec3 middle = blur::middleInWorld(*lamp.part);
    if (!lamp.picture) {
        all.halos.push_back({middle, lamp.facing, flare.colour ? *flare.colour : seenOf(lamp.look.colour), flare.size, kGlow * flare.intensity * std::sqrt(light)});
        return;
    }
    LampFlare& made = all.flares.emplace_back(LampFlare{lamp.part, *lamp.picture, car.frame.toLocal(middle), car.frame.directionToLocal(lamp.facing)});
    made.brightness = flare.intensity * (flare.followsLamp ? light : lamp.lit);
    if (flare.colour)
        made.colour = lightOf(*flare.colour);
    else if (flare.followsLamp)
        made.colour = lamp.look.colour;
}

// Light on the road --------------------------------------------------------------------------------------

/// The lamps of a car that throw one light together.
struct Cluster {
    Colour light{};
    float all = 0;              ///< how much light there is in it
    Vec3 middle{}, facing{};    ///< in the car, each lamp with as much weight as it has light
    Vec3 low{100, 100, 100}, high{-100, -100, -100};

    void add(const ShiningLamp& lamp, const Frame& car)
    {
        constexpr float kUsual = 0.045f; // square metres: a brake light
        const Vec3 half = (lamp.part->element->high - lamp.part->element->low) * 0.5f, at = car.toLocal(blur::middleInWorld(*lamp.part));
        const float size = std::sqrt((2 * half.x + 2 * half.z) * 2 * half.y / kUsual); // (a lamp is flat: only two of its sides count)
        const float bright = std::clamp(size, 0.15f, 1.5f) * lamp.look.brightness * lamp.lit;
        const Colour colour = lamp.cookie->colour ? lightOf(*lamp.cookie->colour) : lamp.look.colour;
        for (std::size_t i = 0; i < light.size(); ++i)
            light[i] += colour[i] * bright;
        all += bright;
        middle = middle + at * bright;
        facing = facing + car.directionToLocal(lamp.facing) * bright;
        low = {std::min(low.x, at.x - half.x), std::min(low.y, at.y - half.y), std::min(low.z, at.z - half.z)};
        high = {std::max(high.x, at.x + half.x), std::max(high.y, at.y + half.y), std::max(high.z, at.z + half.z)};
    }
};

/// Of one corner of a car. The bigger the lamps, the wider is the light that they throw.
std::optional<Cookie> cookieOf(const Cluster& cluster, const CookieSetup& setup, const Road& road)
{
    constexpr float kLamp = 0.5f, kBrightest = 2; // how bright a brake light is, against the headlights; and how many of them one corner can be
    constexpr float kSmallest = 0.7f, kPerMetre = 3.2f, kWidest = 4; // metres on the road, and how they grow with the lamps
    if (cluster.all <= 0.002f || setup.intensity <= 0)
        return std::nullopt;
    const Vec3 middle = cluster.middle * (1 / cluster.all), facing = cluster.facing * (1 / cluster.all);
    const float strength = kLamp * setup.intensity * std::min(1.0f, kBrightest / cluster.all);
    Cookie cookie{.reach = setup.reach, .light = cluster.light * strength, .picture = setup.picture};
    if (length(facing) < 0.3f) { // to all sides: a beacon on the roof
        cookie.isRound = true;
        cookie.seat.place = middle;
        cookie.reach = setup.reach * setup.size;
        return cookie;
    }
    // Down to the road in front of the lamp, where one sees the light of a real one.
    const Vec3 flat = normalized({facing.x, 0, facing.z}, {0, 0, 1}), side = cross({0, 1, 0}, flat), down = normalized(flat * 0.75f - Vec3{0, 1, 0}, {0, -1, 0});
    const Vec3 size = cluster.high - cluster.low;
    const float wide = std::abs(side.x) * size.x + std::abs(side.z) * size.z;
    const float toRoad = std::max(middle.y - road.at(middle.x, middle.z), 0.2f) / -down.y;
    const float onRoad = std::min(kSmallest + kPerMetre * wide, kWidest) * setup.size;
    cookie.seat = looking(middle, down, side);
    cookie.width = onRoad * setup.reach / toRoad;
    cookie.height = std::min(onRoad, 1.6f * toRoad) * setup.reach / toRoad;
    return cookie;
}

/// Where in the car a lamp is: lamps at different corners throw lights of their own.
int cornerOf(const Vec3& place, const Vec3& facing)
{
    constexpr float kMiddle = 0.12f; // metres
    const int side = place.x < -kMiddle ? 0 : place.x > kMiddle ? 2 : 1;
    const int end = facing.z > 0.9f ? 0 : facing.z < -0.9f ? 2 : facing == Vec3{} ? 3 : 1; // front, back, to all sides, mirror
    return end * 3 + side;
}

} // namespace

void addShine(const blur::CarParts& car, const std::vector<ShiningLamp>& lamps, bool isNear, ShineOfCar& all)
{
    std::map<std::tuple<const CookieSetup*, int>, Cluster> clusters;
    for (const ShiningLamp& lamp : lamps) {
        const float light = lamp.look.brightness * lamp.lit;
        if (lamp.part->isGone || light <= 0)
            continue;
        if (lamp.flare != nullptr)
            addFlare(car, lamp, light, all);
        if (isNear && lamp.cookie != nullptr)
            clusters[{lamp.cookie, cornerOf(car.frame.toLocal(blur::middleInWorld(*lamp.part)), car.frame.directionToLocal(lamp.facing))}].add(lamp, car.frame);
    }
    if (clusters.empty())
        return;
    const Road road = roadBelow(car);
    for (const auto& [whose, cluster] : clusters)
        if (std::optional<Cookie> cookie = cookieOf(cluster, *std::get<0>(whose), road))
            all.cookies.push_back(std::move(*cookie));
}

void addHighBeam(const blur::CarParts& car, const CookieSetup& setup, const std::vector<ShiningLamp>& lamps, ShineOfCar& all)
{
    constexpr float kDown = 0.05f, kWide = 0.7f, kHigh = 0.2f; // against its reach: how far it points down, and how big its picture is at the end
    constexpr float kAbove = 1.2f, kBright = 2;                // metres above the lamps, and times as bright: from where they are it would hardly touch the road
    if (lamps.empty() || !setup.isOn || setup.intensity <= 0)
        return;
    Vec3 middle{};
    Colour light{};
    for (const ShiningLamp& lamp : lamps) {
        const float share = 1 / static_cast<float>(lamps.size());
        middle = middle + car.frame.toLocal(blur::middleInWorld(*lamp.part)) * share;
        const Colour colour = (setup.colour ? lightOf(*setup.colour) : lamp.look.colour) * (kBright * share * lamp.look.brightness * lamp.lit * setup.intensity);
        for (std::size_t i = 0; i < light.size(); ++i)
            light[i] += colour[i];
    }
    all.cookies.push_back({.seat = looking(middle + Vec3{0, kAbove, 0}, normalized({0, -kDown, 1}, {0, 0, 1}), {1, 0, 0}),
                           .reach = setup.reach,
                           .width = kWide * setup.reach * setup.size,
                           .height = kHigh * setup.reach * setup.size,
                           .light = light,
                           .picture = setup.picture});
}

Headlights headlightsOf(const CookieSetup& setup, const LampLook& look)
{
    static const CookieSetup s_usual = CarLightSetup{}.of(LampGroup::Headlights).cookie;
    Headlights headlights = usualHeadlights();
    if (setup == s_usual)
        return headlights;
    headlights.colour = setup.colour ? lightOf(*setup.colour) : look.colour;
    headlights.width *= setup.size * setup.reach / headlights.reach;
    headlights.height *= setup.size * setup.reach / headlights.reach;
    headlights.reach = setup.reach;
    headlights.strength *= setup.isOn ? setup.intensity : 0;
    headlights.picture = setup.picture;
    return headlights;
}

Colour paintOf(const blur::CarParts& car)
{
    constexpr int kPaint = 1; // of Lamp::kind
    struct Paint {
        std::byte unknown00[0x18];
        float colour[3];
    };
    for (const blur::PartsOfKind& kind : car.parts)
        for (const blur::Part& part : kind.places)
            if (part.element != nullptr && part.lamp != nullptr && part.lamp->kind == kPaint) {
                Colour colour{};
                std::ranges::copy(reinterpret_cast<const Paint*>(part.lamp)->colour, colour.begin());
                const float most = std::max({colour[0], colour[1], colour[2], 0.02f});
                const auto seen = [most](float part) { return std::pow(std::clamp(part / most, 0.0f, 1.0f), 0.6f); }; // (the game keeps it as light)
                return {seen(colour[0]), seen(colour[1]), seen(colour[2])};
            }
    return {1, 1, 1};
}

void addUnderglow(const blur::CarParts& car, const UnderglowSetup& setup, const Colour& colour, float intensity, ShineOfCar& all)
{
    constexpr float kHigh = 0.45f;  // metres above the road: below the floor of the cabin, so nobody in there gets lit
    constexpr float kInside = 0.3f, kBelowFront = 0.5f, kBelowBack = 0.45f; // metres from the sides of the car
    constexpr float kFades = 1.25f; // the ends of a strip are too faint to be seen, so one that should look as wide as the car is longer
    constexpr std::string_view kNames[] = {"Underglow Front", "Underglow Back", "Underglow Left", "Underglow Right"};
    if (intensity <= 0)
        return;
    const Road road = roadBelow(car);
    const Body body = bodyOf(car);
    const Vec3 down = road.up() * -1;
    const float middleOfAll = (road.front.forward + road.back.forward) / 2;
    std::vector<Cookie> own, usual;
    for (std::size_t i = 0; i < std::size(kNames); ++i) {
        const bool isAcross = i < 2; // at the front and at the back
        const auto add = [&](std::vector<Cookie>& cookies, Vec3 middle, float half) {
            middle.y = road.at(middle.x, middle.z) + kHigh;
            const float reach = 2 * std::max(half, setup.reach); // metres: there it has faded to nothing, and its ends should still be lit
            const auto atReach = [reach](float onRoad) { return 2 * onRoad * reach / kHigh; };
            cookies.push_back({.seat = looking(middle, down, isAcross ? Vec3{1, 0, 0} : Vec3{0, 0, 1}),
                               .reach = reach,
                               .width = atReach(half),
                               .height = atReach(setup.reach),
                               .light = lightOf(colour) * intensity,
                               .picture = setup.picture,
                               .isSteady = true});
        };
        // Four lights with dark places at the wheels: the sides shine between the tyres, front and back along the bumpers.
        const float room = isAcross ? body.side * kFades : (road.front.forward - road.back.forward) / 2 - road.tyre, half = room * setup.length;
        const float side = (i == 2 ? -1.0f : 1.0f) * (body.side - kInside);
        add(usual, isAcross ? Vec3{0, 0, i == 0 ? body.front - kBelowFront : body.back + kBelowBack} : Vec3{side, 0, middleOfAll}, half);
        const std::optional<PartNumbers> numbers = knownNumbersOfOwnPart(kNames[i]);
        const blur::Part* const part = numbers ? partIn(car, *numbers) : nullptr;
        if (part == nullptr)
            continue;
        constexpr float kSmallest = 0.2f; // metres. An empty point has no size
        const Vec3 size = part->element->high - part->element->low;
        const float wideOrLong = part->mesh == nullptr ? 0 : isAcross ? size.x : size.z;
        add(own, part->element->seat.toWorld(blur::middleOf(*part)), wideOrLong > kSmallest ? wideOrLong / 2 : half);
    }
    if (own.empty() && !setup.isThere.value_or(false))
        return;
    std::ranges::move(!own.empty() ? own : usual, std::back_inserter(all.cookies));
    const Colour light = lightOf(colour) * intensity;
    all.below = std::min(std::max({light[0], light[1], light[2]}), 1.0f);
}

} // namespace addon
