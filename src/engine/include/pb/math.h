// Platinum Banner - minimal linear algebra.
//
// Conventions (engine-wide):
//   * Right-handed world, +Z up, +X forward at yaw 0.
//   * Column vectors: p' = M * p. Mat4 storage is column-major (m[col*4+row]),
//     which matches HLSL's default column_major packing with mul(M, v).
//   * Clip space is Direct3D style: depth in [0, 1].
#pragma once

#include <cmath>

namespace pb {

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float radians(float deg) { return deg * (kPi / 180.0f); }

struct Vec3 {
    float x = 0, y = 0, z = 0;
};

inline constexpr Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline constexpr Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline constexpr Vec3 operator-(Vec3 a) { return {-a.x, -a.y, -a.z}; }
inline constexpr Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline constexpr Vec3 operator*(float s, Vec3 a) { return a * s; }
inline constexpr Vec3& operator+=(Vec3& a, Vec3 b) { a = a + b; return a; }
inline constexpr float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline constexpr Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }
// Returns the zero vector for (near-)zero input instead of NaN.
Vec3 normalize(Vec3 a);
inline constexpr Vec3 lerp(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }

struct Vec2 {
    float x = 0, y = 0;
};

// Component access by axis index (0 = x, 1 = y, 2 = z).
inline constexpr float axis(const Vec3& v, int i) { return i == 0 ? v.x : (i == 1 ? v.y : v.z); }
inline constexpr float& axis(Vec3& v, int i) { return i == 0 ? v.x : (i == 1 ? v.y : v.z); }
inline float lengthXY(Vec3 a) { return std::sqrt(a.x * a.x + a.y * a.y); }

struct Vec4 {
    float x = 0, y = 0, z = 0, w = 0;
};

struct Mat4 {
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

    constexpr float& at(int row, int col) { return m[col * 4 + row]; }
    constexpr float at(int row, int col) const { return m[col * 4 + row]; }

    static Mat4 identity() { return {}; }
    static Mat4 translation(Vec3 t);
    static Mat4 scale(Vec3 s);
    static Mat4 rotationX(float radians);
    static Mat4 rotationY(float radians);
    static Mat4 rotationZ(float radians);
    // Right-handed view matrix; camera looks along `forward`, view space is
    // +X right, +Y up, -Z forward.
    static Mat4 lookTo(Vec3 eye, Vec3 forward, Vec3 up);
    // Right-handed perspective, D3D depth range [0, 1].
    static Mat4 perspective(float fovYRadians, float aspect, float zNear, float zFar);
};

Mat4 operator*(const Mat4& a, const Mat4& b);
Vec4 operator*(const Mat4& a, Vec4 v);
// Transforms a point (w = 1) and performs the perspective divide.
Vec3 transformPoint(const Mat4& a, Vec3 p);

}  // namespace pb
