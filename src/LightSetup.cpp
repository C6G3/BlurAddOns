#include "LightSetup.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace addon {
namespace {

Vec3 placeFrom(const std::array<float, 3>& numbers) { return {numbers[0], numbers[1], numbers[2]}; }

LightSetup lightIn(settings::Group& group, const std::string& name)
{
    constexpr float kFarthest = 20; // metres
    LightSetup light{.name = name};
    group.read("brightness", light.brightness, 0, 50);
    group.read("on", light.isOn);
    group.read("fade", light.fade, 0, 10);

    settings::Group cookie = group.group("cookie");
    cookie.readNumbers<3>("from", light.point, -kFarthest, kFarthest, placeFrom);
    cookie.readNumbers<3>("towards", light.towards, -kFarthest, kFarthest, placeFrom);
    cookie.read("angle", light.angle, 1, 170);
    cookie.read("reach", light.reach, 0, kFarthest);
    cookie.with("colour", [&](const settings::Node& node) { light.colour = colourIn(settings::textIn(node)); });
    cookie.read("intensity", light.strength, 0, 100);
    cookie.finish();
    group.finish();
    return light;
}

} // namespace

std::vector<LightSetup> lightsIn(settings::Group cabin)
{
    std::vector<LightSetup> lights;
    for (auto& [name, group] : cabin.groups())
        lights.push_back(lightIn(group, name));
    return lights;
}

LampNumbers lampIn(const Frame& car, const LightSetup& light, float shown)
{
    constexpr float kCore = 0.55f; // of the angle: up to there it is as bright as in its middle
    constexpr float kReadingLamp = 3; // so bright that one also finds things on black leather
    const auto cosine = [&light](float part) { return std::cos(light.angle * part * std::numbers::pi_v<float> / 360); };
    const Vec3 place = car.toWorld(light.point.value_or(Vec3{})), direction = normalized(car.toWorld(light.towards) - place, car.up * -1);
    const float edge = cosine(1), power = kReadingLamp * light.strength * shown;
    return {{place.x, place.y, place.z}, 1 / std::max(light.reach * light.reach, 1e-4f), {direction.x, direction.y, direction.z}, edge,
            {light.colour[0] * power, light.colour[1] * power, light.colour[2] * power}, 1 / std::max(cosine(kCore) - edge, 1e-4f)};
}

} // namespace addon
