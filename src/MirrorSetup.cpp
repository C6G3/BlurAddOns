#include "MirrorSetup.hpp"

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

constexpr float kMostAside = 70;     // degrees
constexpr float kLeast = 1, kMost = 90;

void set(MirrorSetup& mirror, std::string_view key, std::string_view value)
{
    if (compareNoCase(key, "Texture") == 0) {
        mirror.texture = value;
    } else if (compareNoCase(key, "Look") == 0) {
        const auto [right, up] = numbersIn<2>(value, -kMostAside, kMostAside);
        mirror.right = right;
        mirror.up = up;
    } else if (compareNoCase(key, "See") == 0) {
        const auto [wide, high] = numbersIn<2>(value, kLeast, kMost);
        mirror.wide = wide;
        mirror.high = high;
    } else if (compareNoCase(key, "Brightness") == 0) {
        mirror.brightness = numberIn(value, 0, 10);
    } else {
        throw std::runtime_error("it should be Texture, Look, See or Brightness");
    }
}

float slope(float degrees) { return std::tan(std::clamp(degrees, -80.0f, 80.0f) * std::numbers::pi_v<float> / 180); }

/// Moves a stretch until it lies between 0 and 1; one that is longer than that fills all of it.
std::pair<float, float> movedInside(float first, float last)
{
    if (last - first >= 1)
        return {0.0f, 1.0f};
    const float back = std::max(last - 1, 0.0f) - std::max(-first, 0.0f);
    return {first - back, last - back};
}

} // namespace

std::vector<MirrorSetup> mirrorsIn(std::string_view ini, const std::function<void(const std::string&)>& complain)
{
    std::vector<MirrorSetup> mirrors;
    for (const Section& section : sectionsOf(ini, "mirror")) {
        MirrorSetup mirror{.name = section.name};
        for (const auto& [key, value] : section.lines) {
            try {
                set(mirror, key, value);
            } catch (const std::exception& error) {
                complain(std::format("[Mirror {}] {}={}: {}", section.name, key, value, error.what()));
            }
        }
        if (mirror.texture.empty())
            complain(std::format("[Mirror {}] doesn't say which Texture= it is", section.name));
        else
            mirrors.push_back(std::move(mirror));
    }
    return mirrors;
}

Cutting cuttingFor(const MirrorSetup& mirror, float across, float upright)
{
    const auto part = [](float middle, float whole, float edge) {
        return movedInside(0.5f + 0.5f * slope(middle - whole / 2) / edge, 0.5f + 0.5f * slope(middle + whole / 2) / edge);
    };
    const auto [left, right] = part(-mirror.right, mirror.wide, across);
    const auto [top, bottom] = part(-mirror.up, mirror.high, upright);
    return {left, top, right, bottom};
}

} // namespace addon
