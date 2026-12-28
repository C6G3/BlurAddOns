#pragma once
// Places and directions, as the game has them: to the right, up, forward.

#include <algorithm>
#include <cmath>

namespace addon {

struct Vec3 {
    float x = 0, y = 0, z = 0;

    friend Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    friend Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    friend Vec3 operator*(const Vec3& a, float share) { return {a.x * share, a.y * share, a.z * share}; }
    friend bool operator==(const Vec3&, const Vec3&) = default;
};

inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(const Vec3& a) { return std::sqrt(dot(a, a)); }
inline Vec3 normalized(const Vec3& a, const Vec3& otherwise)
{
    const float size = length(a);
    return size > 1e-6f ? a * (1 / size) : otherwise;
}

/// Something that stands somewhere in the world, such as a car: its axes, and its zero point.
struct Frame {
    Vec3 right{1, 0, 0}, up{0, 1, 0}, forward{0, 0, 1};
    Vec3 place;

    Vec3 toWorld(const Vec3& local) const { return place + right * local.x + up * local.y + forward * local.z; }
    friend bool operator==(const Frame&, const Frame&) = default;
};

} // namespace addon
