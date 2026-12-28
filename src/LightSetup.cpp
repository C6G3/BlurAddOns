#include "LightSetup.hpp"

#include "Sections.hpp"
#include "Text.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace addon {
namespace {

constexpr float kFarthest = 20; // metres

Vec3 placeIn(std::string_view text)
{
    const auto [x, y, z] = numbersIn<3>(text, -kFarthest, kFarthest);
    return {x, y, z};
}

void set(LightSetup& light, std::string_view key, std::string_view value)
{
    const auto is = [key](std::string_view name) { return compareNoCase(key, name) == 0; };
    if (is("Texture"))
        light.texture = value;
    else if (is("Brightness"))
        light.brightness = numberIn(value, 0, 50);
    else if (is("Off"))
        light.off = colourIn(value);
    else if (is("On"))
        light.isOn = numberIn(value, 0, 1) != 0;
    else if (is("Fade"))
        light.fade = numberIn(value, 0, 10);
    else if (is("Point"))
        light.point = placeIn(value);
    else if (is("Towards"))
        light.towards = placeIn(value);
    else if (is("Angle"))
        light.angle = numberIn(value, 1, 170);
    else if (is("Reach"))
        light.reach = numberIn(value, 0, kFarthest);
    else if (is("Colour"))
        light.colour = colourIn(value);
    else if (is("Strength"))
        light.strength = numberIn(value, 0, 100);
    else
        throw std::runtime_error("it should be Texture, Brightness, Off, On, Fade, Point, Towards, Angle, Reach, Colour or Strength");
}

} // namespace

std::vector<LightSetup> lightsIn(std::string_view ini, const std::function<void(const std::string&)>& complain)
{
    std::vector<LightSetup> lights;
    for (const Section& section : sectionsOf(ini, "light")) {
        LightSetup light{.name = section.name};
        for (const auto& [key, value] : section.lines) {
            try {
                set(light, key, value);
            } catch (const std::exception& error) {
                complain(std::format("[Light {}] {}={}: {}", section.name, key, value, error.what()));
            }
        }
        if (light.texture.empty() && light.reach == 0)
            complain(std::format("[Light {}] has no Texture= and no Reach=, so nobody would see it", section.name));
        else
            lights.push_back(std::move(light));
    }
    return lights;
}

LampNumbers lampIn(const Frame& car, const LightSetup& light, float shown)
{
    constexpr float kCore = 0.55f; // of the angle: up to there it is as bright as in its middle
    constexpr float kReadingLamp = 3; // so bright that one also finds things on black leather
    const auto cosine = [&light](float part) { return std::cos(light.angle * part * std::numbers::pi_v<float> / 360); };
    const Vec3 place = car.toWorld(light.point), direction = normalized(car.toWorld(light.towards) - place, car.up * -1);
    const float edge = cosine(1), power = kReadingLamp * light.strength * shown;
    return {{place.x, place.y, place.z}, 1 / std::max(light.reach * light.reach, 1e-4f), {direction.x, direction.y, direction.z}, edge,
            {light.colour[0] * power, light.colour[1] * power, light.colour[2] * power}, 1 / std::max(cosine(kCore) - edge, 1e-4f)};
}

} // namespace addon
