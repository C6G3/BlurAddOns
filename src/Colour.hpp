#pragma once
// Colours: red, green and blue, from 0 to 1.

#include "SettingsTree.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>

namespace addon {

using Colour = std::array<float, 3>;

/// "FFC8A0", as on web pages. Throws std::runtime_error.
inline Colour colourIn(std::string_view text)
{
    const std::uint32_t value = settings::colourFrom(text);
    const auto part = [value](int bits) { return static_cast<float>(value >> bits & 0xFF) / 255; };
    return {part(16), part(8), part(0)};
}

inline std::string textOf(const Colour& colour)
{
    const auto part = [&colour](std::size_t i) { return static_cast<int>(std::lround(std::clamp(colour[i], 0.0f, 1.0f) * 255)); };
    return std::format("{:02X}{:02X}{:02X}", part(0), part(1), part(2));
}

inline Colour operator*(const Colour& colour, float share) { return {colour[0] * share, colour[1] * share, colour[2] * share}; }

} // namespace addon
