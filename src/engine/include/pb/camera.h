// Platinum Banner - free-fly debug camera.
#pragma once

#include "pb/input.h"
#include "pb/math.h"

namespace pb {

struct Camera {
    Vec3 position{0, 0, 0};
    float yaw = 0;    // radians about +Z; 0 looks along +X, positive turns left (+Y)
    float pitch = 0;  // radians; positive looks up
    float fovY = radians(70.0f);
    float zNear = 0.1f;
    float zFar = 5000.0f;

    Vec3 forward() const;
    Vec3 right() const;
    Mat4 view() const;
    Mat4 projection(float aspect) const;
    Mat4 viewProjection(float aspect) const { return projection(aspect) * view(); }
};

struct FlyCameraSettings {
    float moveSpeed = 6.0f;          // m/s
    float fastMultiplier = 5.0f;     // while LeftShift / left stick click
    float mouseSensitivity = 0.0022f;  // radians per raw mouse count
    float padLookSpeed = 2.6f;       // radians/s at full stick deflection
    float maxPitch = radians(89.0f);
};

// Applies one frame of keyboard/mouse/gamepad input. Mouse look only applies
// while the mouse is captured, so UI interaction never spins the camera.
void updateFlyCamera(Camera& cam, const InputState& in, float dtSeconds,
                     const FlyCameraSettings& settings = {});

}  // namespace pb
