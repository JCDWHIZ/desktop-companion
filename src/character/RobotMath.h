#pragma once

#include <array>
#include <cmath>

// Minimal column-major maths for the character rig. Kept free of Qt so the rig
// and animator can be tested without a GUI.
namespace robot {

inline constexpr float pi = 3.14159265358979f;
constexpr float radians(float degrees) noexcept { return degrees * pi / 180.0f; }

struct Vec3 {
    float x{}, y{}, z{};
    friend Vec3 operator+(Vec3 a, Vec3 b) noexcept { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    friend Vec3 operator-(Vec3 a, Vec3 b) noexcept { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    friend Vec3 operator*(Vec3 a, float s) noexcept { return {a.x * s, a.y * s, a.z * s}; }
};

inline float dot(Vec3 a, Vec3 b) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) noexcept
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float length(Vec3 a) noexcept { return std::sqrt(dot(a, a)); }
inline Vec3 normalized(Vec3 a) noexcept { return a * (1.0f / std::fmax(length(a), 1e-6f)); }

// Affine transform: three basis columns plus translation.
struct Transform {
    Vec3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}, t{};

    [[nodiscard]] Vec3 direction(Vec3 v) const noexcept { return x * v.x + y * v.y + z * v.z; }
    [[nodiscard]] Vec3 point(Vec3 v) const noexcept { return direction(v) + t; }
    friend Transform operator*(const Transform& a, const Transform& b) noexcept
    {
        return {a.direction(b.x), a.direction(b.y), a.direction(b.z), a.point(b.t)};
    }
    void write(float* m) const noexcept
    {
        const float values[16]{x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, t.x, t.y, t.z, 1};
        for (int i = 0; i < 16; ++i) m[i] = values[i];
    }
};

inline Transform translation(Vec3 v) noexcept { Transform m; m.t = v; return m; }
inline Transform scaling(Vec3 s) noexcept { return {{s.x, 0, 0}, {0, s.y, 0}, {0, 0, s.z}, {}}; }
inline Transform rotateX(float degrees) noexcept
{
    const float c = std::cos(radians(degrees)), s = std::sin(radians(degrees));
    return {{1, 0, 0}, {0, c, s}, {0, -s, c}, {}};
}
inline Transform rotateY(float degrees) noexcept
{
    const float c = std::cos(radians(degrees)), s = std::sin(radians(degrees));
    return {{c, 0, -s}, {0, 1, 0}, {s, 0, c}, {}};
}
inline Transform rotateZ(float degrees) noexcept
{
    const float c = std::cos(radians(degrees)), s = std::sin(radians(degrees));
    return {{c, s, 0}, {-s, c, 0}, {0, 0, 1}, {}};
}

// Blends two rotations and re-orthonormalises; adequate for partial overrides.
inline Transform blendRotation(const Transform& a, const Transform& b, float w) noexcept
{
    const Vec3 y = normalized(a.y * (1 - w) + b.y * w);
    const Vec3 z0 = a.z * (1 - w) + b.z * w;
    const Vec3 x = normalized(cross(y, z0));
    return {x, y, cross(x, y), {}};
}

// Smallest rotation that turns unit vector a onto unit vector b.
inline Transform shortestArc(Vec3 a, Vec3 b) noexcept
{
    const Vec3 v = cross(a, b);
    const float k = 1.0f / std::fmax(1.0f + dot(a, b), 1e-3f);
    return {{1 - k * (v.y * v.y + v.z * v.z), v.z + k * v.x * v.y, -v.y + k * v.x * v.z},
            {-v.z + k * v.x * v.y, 1 - k * (v.x * v.x + v.z * v.z), v.x + k * v.y * v.z},
            {v.y + k * v.x * v.z, -v.x + k * v.y * v.z, 1 - k * (v.x * v.x + v.y * v.y)}, {}};
}

inline float clamp01(float v) noexcept { return std::fmin(std::fmax(v, 0.0f), 1.0f); }
inline float smooth(float a, float b, float v) noexcept
{
    const float t = clamp01((v - a) / (b - a));
    return t * t * (3 - 2 * t);
}

} // namespace robot
