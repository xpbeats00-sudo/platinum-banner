#include "pb/math.h"

namespace pb {

Vec3 normalize(Vec3 a) {
    const float len = length(a);
    if (len < 1e-12f) return {};
    return a * (1.0f / len);
}

Mat4 Mat4::translation(Vec3 t) {
    Mat4 r;
    r.at(0, 3) = t.x;
    r.at(1, 3) = t.y;
    r.at(2, 3) = t.z;
    return r;
}

Mat4 Mat4::scale(Vec3 s) {
    Mat4 r;
    r.at(0, 0) = s.x;
    r.at(1, 1) = s.y;
    r.at(2, 2) = s.z;
    return r;
}

Mat4 Mat4::rotationX(float a) {
    Mat4 r;
    const float c = std::cos(a), s = std::sin(a);
    r.at(1, 1) = c; r.at(1, 2) = -s;
    r.at(2, 1) = s; r.at(2, 2) = c;
    return r;
}

Mat4 Mat4::rotationY(float a) {
    Mat4 r;
    const float c = std::cos(a), s = std::sin(a);
    r.at(0, 0) = c;  r.at(0, 2) = s;
    r.at(2, 0) = -s; r.at(2, 2) = c;
    return r;
}

Mat4 Mat4::rotationZ(float a) {
    Mat4 r;
    const float c = std::cos(a), s = std::sin(a);
    r.at(0, 0) = c; r.at(0, 1) = -s;
    r.at(1, 0) = s; r.at(1, 1) = c;
    return r;
}

Mat4 Mat4::lookTo(Vec3 eye, Vec3 forward, Vec3 up) {
    const Vec3 f = normalize(forward);
    const Vec3 r = normalize(cross(f, up));
    const Vec3 u = cross(r, f);
    Mat4 v;
    v.at(0, 0) = r.x;  v.at(0, 1) = r.y;  v.at(0, 2) = r.z;  v.at(0, 3) = -dot(r, eye);
    v.at(1, 0) = u.x;  v.at(1, 1) = u.y;  v.at(1, 2) = u.z;  v.at(1, 3) = -dot(u, eye);
    v.at(2, 0) = -f.x; v.at(2, 1) = -f.y; v.at(2, 2) = -f.z; v.at(2, 3) = dot(f, eye);
    return v;
}

Mat4 Mat4::perspective(float fovY, float aspect, float zn, float zf) {
    const float f = 1.0f / std::tan(fovY * 0.5f);
    Mat4 p;
    for (float& e : p.m) e = 0.0f;
    p.at(0, 0) = f / aspect;
    p.at(1, 1) = f;
    p.at(2, 2) = zf / (zn - zf);
    p.at(2, 3) = zn * zf / (zn - zf);
    p.at(3, 2) = -1.0f;
    return p;
}

Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 r;
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            float s = 0.0f;
            for (int k = 0; k < 4; ++k) s += a.at(row, k) * b.at(k, col);
            r.at(row, col) = s;
        }
    }
    return r;
}

Vec4 operator*(const Mat4& a, Vec4 v) {
    return {
        a.at(0, 0) * v.x + a.at(0, 1) * v.y + a.at(0, 2) * v.z + a.at(0, 3) * v.w,
        a.at(1, 0) * v.x + a.at(1, 1) * v.y + a.at(1, 2) * v.z + a.at(1, 3) * v.w,
        a.at(2, 0) * v.x + a.at(2, 1) * v.y + a.at(2, 2) * v.z + a.at(2, 3) * v.w,
        a.at(3, 0) * v.x + a.at(3, 1) * v.y + a.at(3, 2) * v.z + a.at(3, 3) * v.w,
    };
}

Vec3 transformPoint(const Mat4& a, Vec3 p) {
    const Vec4 r = a * Vec4{p.x, p.y, p.z, 1.0f};
    if (std::fabs(r.w) < 1e-12f) return {r.x, r.y, r.z};
    const float inv = 1.0f / r.w;
    return {r.x * inv, r.y * inv, r.z * inv};
}

}  // namespace pb
