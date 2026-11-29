#include "pb/math.h"
#include "pb_test.h"

using namespace pb;

PB_TEST(vec3_cross_is_right_handed) {
    const Vec3 z = cross({1, 0, 0}, {0, 1, 0});
    PB_CHECK_NEAR(z.x, 0, 1e-6);
    PB_CHECK_NEAR(z.y, 0, 1e-6);
    PB_CHECK_NEAR(z.z, 1, 1e-6);
}

PB_TEST(normalize_zero_is_zero_not_nan) {
    const Vec3 n = normalize({0, 0, 0});
    PB_CHECK(n.x == 0 && n.y == 0 && n.z == 0);
    PB_CHECK_NEAR(length(normalize({3, 4, 12})), 1.0, 1e-6);
}

PB_TEST(mat4_identity_multiply) {
    const Mat4 t = Mat4::translation({1, 2, 3});
    const Mat4 r = Mat4::identity() * t;
    for (int i = 0; i < 16; ++i) PB_CHECK_NEAR(r.m[i], t.m[i], 1e-6);
}

PB_TEST(mat4_compose_order_is_column_vector) {
    // M = T * S: scale first, then translate.
    const Mat4 m = Mat4::translation({10, 0, 0}) * Mat4::scale({2, 2, 2});
    const Vec3 p = transformPoint(m, {1, 1, 1});
    PB_CHECK_NEAR(p.x, 12, 1e-5);
    PB_CHECK_NEAR(p.y, 2, 1e-5);
    PB_CHECK_NEAR(p.z, 2, 1e-5);
}

PB_TEST(rotation_z_turns_x_toward_y) {
    const Vec3 p = transformPoint(Mat4::rotationZ(radians(90)), {1, 0, 0});
    PB_CHECK_NEAR(p.x, 0, 1e-5);
    PB_CHECK_NEAR(p.y, 1, 1e-5);
}

PB_TEST(rotation_x_turns_y_toward_z) {
    const Vec3 p = transformPoint(Mat4::rotationX(radians(90)), {0, 1, 0});
    PB_CHECK_NEAR(p.y, 0, 1e-5);
    PB_CHECK_NEAR(p.z, 1, 1e-5);
}

PB_TEST(look_to_maps_forward_to_negative_z) {
    const Mat4 v = Mat4::lookTo({5, 5, 5}, {1, 0, 0}, {0, 0, 1});
    const Vec3 ahead = transformPoint(v, {15, 5, 5});
    PB_CHECK_NEAR(ahead.x, 0, 1e-5);
    PB_CHECK_NEAR(ahead.y, 0, 1e-5);
    PB_CHECK_NEAR(ahead.z, -10, 1e-5);
    // World +Z is view +Y (up); world -Y is view +X (right) when facing +X.
    const Vec3 above = transformPoint(v, {5, 5, 6});
    PB_CHECK_NEAR(above.y, 1, 1e-5);
    const Vec3 right = transformPoint(v, {5, 4, 5});
    PB_CHECK_NEAR(right.x, 1, 1e-5);
}

PB_TEST(perspective_depth_range_is_zero_to_one) {
    const float zn = 0.5f, zf = 100.0f;
    const Mat4 p = Mat4::perspective(radians(60), 16.0f / 9.0f, zn, zf);
    PB_CHECK_NEAR(transformPoint(p, {0, 0, -zn}).z, 0.0, 1e-5);
    PB_CHECK_NEAR(transformPoint(p, {0, 0, -zf}).z, 1.0, 1e-4);
    // A point at the top edge of the frustum lands on NDC y = 1.
    const float d = 10.0f;
    const float top = d * std::tan(radians(30));
    PB_CHECK_NEAR(transformPoint(p, {0, top, -d}).y, 1.0, 1e-5);
}
