#pragma once
// Lets a lamp in the cabin shine on the car. The game lights a car as a whole, from the sky and from lamps far away. But the pixel shaders of its
// materials know everything that a lamp needs: where the thing is that a pixel shows, which way it faces, and how much light arrives there. So a
// copy of the shader gets some instructions more, which add the light of the lamps to that. Everything else stays: colour, picture, lacquer. The
// driver has shaders of another kind, and they know it as well.
//
// This works on the compiled shader, a list of numbers that Microsoft has described for driver makers (Windows Driver Kit, "Direct3D Shader
// Codes"). tests/ShadersMain.cpp tries it with all shaders of the game.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace addon {

inline constexpr std::size_t kMostLamps = 3; ///< that shine at the same time

/// One lamp, in the world.
struct LampNumbers {
    float place[3], perReach;     ///< 1 / (how far it goes, squared)
    float direction[3], edge;     ///< the cosine at the edge of its cone
    float light[3], soft;         ///< how fast it gets brighter from there to the middle
};

/// What the new instructions read. No shader of the game uses these registers.
struct LampRegisters {
    static constexpr unsigned kFirst = 212;

    LampNumbers lamps[kMostLamps];
    float eye[3];                 ///< where the picture is seen from
    float least = 1e-4f;          ///< smaller than any light
};
static_assert(sizeof(LampRegisters) == 10 * 4 * sizeof(float));

/// The same pixel shader with so many lamps in it: the first ones in the registers. Nothing when it draws no part of a car and no driver.
std::optional<std::vector<std::uint32_t>> withLamps(std::span<const std::uint32_t> shader, std::size_t count);

} // namespace addon
