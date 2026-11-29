// Platinum Banner - character controller (original implementation).
//
// A box-shaped character walking on static geometry: acceleration-based
// ground and air movement, sprint, crouch with head-room check, jumping with a
// short grace period after leaving a ledge, and gravity. Tuning values are
// placeholders chosen for a responsive feel; they are not taken from any game.
#pragma once

#include "pb/collision.h"
#include "pb/math.h"

namespace pb::game {

struct CharacterSettings {
    float walkSpeed = 5.5f;       // m/s
    float sprintSpeed = 8.5f;
    float crouchSpeed = 2.8f;
    float groundAccel = 60.0f;    // m/s^2 toward the desired velocity
    float airAccel = 14.0f;
    float jumpSpeed = 6.2f;       // initial upward velocity
    float gravity = 19.6f;
    float maxFallSpeed = 55.0f;
    float radius = 0.35f;         // half width of the body box
    float standHeight = 1.8f;
    float crouchHeight = 1.1f;
    float eyeBelowTop = 0.12f;
    float coyoteTime = 0.10f;     // jump still allowed this long after walking off a ledge
};

struct MoveIntent {
    float forward = 0;  // [-1, 1]
    float right = 0;    // [-1, 1]
    float yaw = 0;      // facing, radians about +Z; 0 = +X
    bool jump = false;  // pressed this step
    bool sprint = false;
    bool crouch = false;
};

class CharacterController {
public:
    CharacterSettings settings;
    Vec3 position;  // centre of the feet
    Vec3 velocity;
    bool grounded = false;
    bool crouched = false;

    float height() const { return crouched ? settings.crouchHeight : settings.standHeight; }
    Aabb bounds() const { return boundsAt(position, height()); }
    Vec3 eyePosition() const { return position + Vec3{0, 0, height() - settings.eyeBelowTop}; }

    void teleport(Vec3 feet);
    void step(float dt, const MoveIntent& intent, const StaticWorld& world);

private:
    Aabb boundsAt(Vec3 feet, float h) const;
    float airTime_ = 0;
};

// Unit vectors for a yaw (radians about +Z, 0 = +X).
Vec3 forwardFromYaw(float yaw);
Vec3 rightFromYaw(float yaw);
// Look direction including pitch (positive = up).
Vec3 lookDirection(float yaw, float pitch);

}  // namespace pb::game
