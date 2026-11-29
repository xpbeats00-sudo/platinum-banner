#include "pb/camera.h"
#include "pb/input.h"
#include "pb_test.h"

using namespace pb;

PB_TEST(input_pressed_edge_fires_once) {
    InputState in;
    in.setKey(Key::W, true);
    PB_CHECK(in.isDown(Key::W));
    PB_CHECK(in.wasPressed(Key::W));
    in.beginFrame();
    in.setKey(Key::W, true);  // OS key repeat
    PB_CHECK(in.isDown(Key::W));
    PB_CHECK(!in.wasPressed(Key::W));
    in.setKey(Key::W, false);
    PB_CHECK(!in.isDown(Key::W));
}

PB_TEST(input_begin_frame_clears_deltas_but_not_held_keys) {
    InputState in;
    in.setKey(Key::A, true);
    in.mouseDeltaX = 5;
    in.wheel = 1;
    in.beginFrame();
    PB_CHECK(in.isDown(Key::A));
    PB_CHECK(in.mouseDeltaX == 0 && in.wheel == 0);
    in.clearAll();
    PB_CHECK(!in.isDown(Key::A));
}

PB_TEST(deadzone_zeroes_small_and_rescales_large) {
    const Stick inside = applyRadialDeadzone(0.1f, 0.1f, 0.24f);
    PB_CHECK(inside.x == 0 && inside.y == 0);
    const Stick full = applyRadialDeadzone(1.0f, 0.0f, 0.24f);
    PB_CHECK_NEAR(full.x, 1.0, 1e-6);
    const Stick edge = applyRadialDeadzone(0.24f + 1e-4f, 0.0f, 0.24f);
    PB_CHECK(edge.x > 0 && edge.x < 0.01f);
    // Diagonal overshoot (corner of a square gate) clamps to unit length.
    const Stick corner = applyRadialDeadzone(1.0f, 1.0f, 0.24f);
    PB_CHECK_NEAR(std::sqrt(corner.x * corner.x + corner.y * corner.y), 1.0, 1e-5);
}

PB_TEST(camera_basis_at_rest) {
    Camera c;
    PB_CHECK_NEAR(c.forward().x, 1, 1e-6);
    PB_CHECK_NEAR(c.right().y, -1, 1e-6);
    c.yaw = radians(90);
    PB_CHECK_NEAR(c.forward().y, 1, 1e-6);
    PB_CHECK_NEAR(c.right().x, 1, 1e-6);
}

PB_TEST(fly_camera_moves_forward_at_configured_speed) {
    Camera c;
    InputState in;
    in.setKey(Key::W, true);
    FlyCameraSettings s;
    s.moveSpeed = 4.0f;
    updateFlyCamera(c, in, 0.5f, s);
    PB_CHECK_NEAR(c.position.x, 2.0, 1e-5);
    PB_CHECK_NEAR(c.position.y, 0.0, 1e-5);
}

PB_TEST(fly_camera_diagonal_is_not_faster) {
    Camera c;
    InputState in;
    in.setKey(Key::W, true);
    in.setKey(Key::D, true);
    FlyCameraSettings s;
    s.moveSpeed = 4.0f;
    updateFlyCamera(c, in, 1.0f, s);
    PB_CHECK_NEAR(length(c.position), 4.0, 1e-4);
}

PB_TEST(fly_camera_mouse_look_requires_capture) {
    Camera c;
    InputState in;
    in.mouseDeltaX = 100;
    updateFlyCamera(c, in, 0.016f);
    PB_CHECK_NEAR(c.yaw, 0.0, 1e-6);
    in.mouseCaptured = true;
    updateFlyCamera(c, in, 0.016f);
    PB_CHECK(c.yaw < 0);  // mouse right turns right (toward -Y)
}

PB_TEST(fly_camera_pitch_is_clamped) {
    Camera c;
    InputState in;
    in.mouseCaptured = true;
    in.mouseDeltaY = -1e6f;
    updateFlyCamera(c, in, 0.016f);
    PB_CHECK(c.pitch <= radians(89.0f) + 1e-5f);
    PB_CHECK(c.pitch > radians(88.0f));
}

PB_TEST(fly_camera_gamepad_moves_and_ignores_disconnected_pad) {
    Camera c;
    InputState in;
    in.pad.leftY = 1.0f;  // not connected: ignored
    updateFlyCamera(c, in, 1.0f);
    PB_CHECK_NEAR(length(c.position), 0.0, 1e-6);
    in.pad.connected = true;
    updateFlyCamera(c, in, 1.0f);
    PB_CHECK(c.position.x > 0);
}
