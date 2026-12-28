#include "MirrorSetup.hpp"

#include "Text.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace addon {
namespace {

constexpr float kMostAside = 70;     // degrees
constexpr float kLeast = 1, kMost = 90;

float number(std::string_view& text)
{
    const std::string_view word = takeUntil(text = trimmed(text), ' ');
    float value = 0;
    if (const auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), value); error != std::errc() || end != word.data() + word.size())
        throw std::runtime_error(std::format("\"{}\" is no number", word));
    return value;
}

std::pair<float, float> twoNumbers(std::string_view text, float least, float most)
{
    const float first = number(text), second = number(text);
    if (!trimmed(text).empty())
        throw std::runtime_error("there are more than two numbers");
    if (std::min(first, second) < least || std::max(first, second) > most)
        throw std::runtime_error(std::format("only numbers from {} to {} make sense", least, most));
    return {first, second};
}

void set(MirrorSetup& mirror, std::string_view key, std::string_view value)
{
    if (compareNoCase(key, "Texture") == 0)
        mirror.texture = value;
    else if (compareNoCase(key, "Look") == 0)
        std::tie(mirror.right, mirror.up) = twoNumbers(value, -kMostAside, kMostAside);
    else if (compareNoCase(key, "See") == 0)
        std::tie(mirror.wide, mirror.high) = twoNumbers(value, kLeast, kMost);
    else if (compareNoCase(key, "Brightness") == 0)
        mirror.brightness = std::clamp(number(value), 0.0f, 10.0f);
    else
        throw std::runtime_error("it should be Texture, Look, See or Brightness");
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
    constexpr std::string_view kSection = "mirror";
    std::vector<MirrorSetup> mirrors;
    std::optional<MirrorSetup> now;
    const auto finish = [&] {
        if (now && now->texture.empty())
            complain(std::format("[Mirror {}] doesn't say which Texture= it is", now->name));
        else if (now)
            mirrors.push_back(*std::move(now));
        now.reset();
    };
    while (!ini.empty()) {
        std::string_view line = trimmed(takeUntil(ini, '\n'));
        if (line.empty() || line.front() == ';')
            continue;
        if (line.front() == '[') {
            finish();
            std::string_view head = trimmed(line.substr(1, line.find(']') - 1));
            if (compareNoCase(head.substr(0, kSection.size()), kSection) == 0)
                now = MirrorSetup{.name = std::string(trimmed(head.substr(kSection.size())))};
            continue;
        }
        if (!now)
            continue;
        const std::string_view key = trimmed(takeUntil(line, '=')), value = trimmed(takeUntil(line, ';'));
        try {
            set(*now, key, value);
        } catch (const std::exception& error) {
            complain(std::format("[Mirror {}] {}={}: {}", now->name, key, value, error.what()));
        }
    }
    finish();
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
