#include "MirrorSetup.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace addon {
namespace {

MirrorSetup mirrorIn(settings::Group& group, const std::string& name)
{
    constexpr float kMostAside = 70; // degrees
    constexpr float kLeast = 1, kMost = 90;
    using Two = std::array<float, 2>;
    MirrorSetup mirror{.name = name};
    group.read("texture", mirror.texture);
    group.with("look", [&](const settings::Node& node) {
        const Two look = settings::numbersIn<2>(node, -kMostAside, kMostAside);
        mirror.right = look[0];
        mirror.up = look[1];
    });
    group.with("see", [&](const settings::Node& node) {
        const Two see = settings::numbersIn<2>(node, kLeast, kMost);
        mirror.wide = see[0];
        mirror.high = see[1];
    });
    group.read("brightness", mirror.brightness, 0, 10);
    group.finish();
    return mirror;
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

std::vector<MirrorSetup> mirrorsIn(settings::Group all)
{
    std::vector<MirrorSetup> mirrors;
    for (auto& [name, group] : all.groups()) {
        MirrorSetup mirror = mirrorIn(group, name);
        if (mirror.texture.empty())
            group.complain("it doesn't say which \"texture\" it is");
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
