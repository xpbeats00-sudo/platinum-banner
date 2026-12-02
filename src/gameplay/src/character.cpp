#include "pb/character.h"

#include <algorithm>
#include <cmath>

namespace pb::game {
namespace {

Vec3 approach(Vec3 current, Vec3 target, float maxDelta) {
    const Vec3 d = target - current;
    const float len = length(d);
    if (len <= maxDelta || len < 1e-6f) return target;
    return current + d * (maxDelta / len);
}

}  // namespace

Vec3 forwardFromYaw(float yaw) { return {std::cos(yaw), std::sin(yaw), 0}; }
Vec3 rightFromYaw(float yaw) { return {std::sin(yaw), -std::cos(yaw), 0}; }
Vec3 lookDirection(float yaw, float pitch) {
    const float cp = std::cos(pitch);
    return {cp * std::cos(yaw), cp * std::sin(yaw), std::sin(pitch)};
}

Aabb CharacterController::boundsAt(Vec3 feet, float h) const {
    const float r = settings.radius;
    return {{feet.x - r, feet.y - r, feet.z}, {feet.x + r, feet.y + r, feet.z + h}};
}

void CharacterController::teleport(Vec3 feet) {
    position = feet;
    velocity = {};
    grounded = false;
    airTime_ = 0;
}

void CharacterController::step(float dt, const MoveIntent& in, const StaticWorld& world) {
    if (dt <= 0.0f) return;

    // Crouch: always allowed to go down; standing up needs head room.
    if (in.crouch) {
        crouched = true;
    } else if (crouched && !world.overlapsAny(boundsAt(position, settings.standHeight))) {
        crouched = false;
    }

    // Horizontal velocity toward the desired direction.
    Vec3 wish = forwardFromYaw(in.yaw) * std::clamp(in.forward, -1.0f, 1.0f) +
                rightFromYaw(in.yaw) * std::clamp(in.right, -1.0f, 1.0f);
    const float wishLen = length(wish);
    if (wishLen > 1.0f) wish = wish * (1.0f / wishLen);
    const float speed = crouched ? settings.crouchSpeed
                                 : (in.sprint && in.forward > 0.1f ? settings.sprintSpeed : settings.walkSpeed);
    const Vec3 horizontal{velocity.x, velocity.y, 0};
    const Vec3 targetH = wish * speed;
    const float accel = grounded ? settings.groundAccel : settings.airAccel;
    const Vec3 newH = approach(horizontal, targetH, accel * dt);
    velocity.x = newH.x;
    velocity.y = newH.y;

    // Jump (with a grace period after leaving the ground).
    if (in.jump && !crouched && (grounded || airTime_ <= settings.coyoteTime) && velocity.z <= 0.0f) {
        velocity.z = settings.jumpSpeed;
        grounded = false;
        airTime_ = settings.coyoteTime + 1.0f;  // consume the grace period
    }

    velocity.z = std::max(velocity.z - settings.gravity * dt, -settings.maxFallSpeed);

    const MoveResult r = world.moveAndSlide(bounds(), velocity * dt);
    position += r.moved;
    if (r.hitWallX) velocity.x = 0;
    if (r.hitWallY) velocity.y = 0;
    if (r.hitCeiling && velocity.z > 0) velocity.z = 0;
    if (r.hitFloor) {
        velocity.z = 0;
        grounded = true;
        airTime_ = 0;
    } else {
        grounded = false;
        airTime_ += dt;
    }
}

}  // namespace pb::game
