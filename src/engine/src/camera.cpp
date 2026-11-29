#include "pb/camera.h"

#include <algorithm>

namespace pb {

Vec3 Camera::forward() const {
    const float cp = std::cos(pitch);
    return {cp * std::cos(yaw), cp * std::sin(yaw), std::sin(pitch)};
}

Vec3 Camera::right() const {
    // cross(forward, +Z) normalised; independent of pitch.
    return {std::sin(yaw), -std::cos(yaw), 0.0f};
}

Mat4 Camera::view() const { return Mat4::lookTo(position, forward(), {0, 0, 1}); }

Mat4 Camera::projection(float aspect) const {
    return Mat4::perspective(fovY, aspect, zNear, zFar);
}

void updateFlyCamera(Camera& cam, const InputState& in, float dt, const FlyCameraSettings& s) {
    // --- Look ---
    if (in.mouseCaptured) {
        cam.yaw -= in.mouseDeltaX * s.mouseSensitivity;
        cam.pitch -= in.mouseDeltaY * s.mouseSensitivity;
    }
    if (in.pad.connected) {
        cam.yaw -= in.pad.rightX * s.padLookSpeed * dt;
        cam.pitch += in.pad.rightY * s.padLookSpeed * dt;
    }
    cam.pitch = std::clamp(cam.pitch, -s.maxPitch, s.maxPitch);
    // Keep yaw bounded so precision does not degrade over long sessions.
    if (cam.yaw > kPi) cam.yaw -= 2.0f * kPi;
    if (cam.yaw < -kPi) cam.yaw += 2.0f * kPi;

    // --- Move ---
    float fwd = 0, strafe = 0, up = 0;
    if (in.isDown(Key::W)) fwd += 1;
    if (in.isDown(Key::S)) fwd -= 1;
    if (in.isDown(Key::D)) strafe += 1;
    if (in.isDown(Key::A)) strafe -= 1;
    if (in.isDown(Key::Space)) up += 1;
    if (in.isDown(Key::LeftCtrl)) up -= 1;
    bool fast = in.isDown(Key::LeftShift);
    if (in.pad.connected) {
        fwd += in.pad.leftY;
        strafe += in.pad.leftX;
        up += in.pad.rightTrigger - in.pad.leftTrigger;
        fast = fast || (in.pad.buttons & PadLS) != 0;
    }

    Vec3 move = cam.forward() * fwd + cam.right() * strafe + Vec3{0, 0, 1} * up;
    const float mag = length(move);
    if (mag > 1.0f) move = move * (1.0f / mag);  // no faster diagonals
    const float speed = s.moveSpeed * (fast ? s.fastMultiplier : 1.0f);
    cam.position += move * (speed * dt);
}

}  // namespace pb
