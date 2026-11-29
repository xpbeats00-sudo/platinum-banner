#include "pb/autopilot.h"

#include <cmath>

namespace pb::game {

PlayerCommand Autopilot::think(const GameWorld& world, float dt) {
    PlayerCommand cmd;
    cmd.move.yaw = world.yaw();
    cmd.pitch = 0;
    if (!world.playerHealth().alive()) return cmd;

    const CharacterController& me = world.player();
    const Vec3 eye = me.eyePosition();
    const float range = world.loadout().empty() ? 0.0f : world.loadout().active().def().range;

    // Out of ammunition entirely: switch to a weapon that still has some.
    if (!world.loadout().empty()) {
        const Weapon& w = world.loadout().active();
        if (w.magazine() == 0 && w.reserve() == 0 && !w.reloading()) {
            for (std::size_t i = 0; i < world.loadout().size(); ++i) {
                const Weapon& other = world.loadout().at(i);
                if (other.magazine() > 0 || other.reserve() > 0) {
                    cmd.selectWeapon = static_cast<int>(i);
                    break;
                }
            }
        }
    }

    // 1. Shoot the nearest visible enemy in range.
    const Enemy* target = nullptr;
    float best = range;
    for (const Enemy& e : world.enemies()) {
        if (!e.health.alive()) continue;
        const Vec3 c = e.bounds().center();
        const float d = length(c - eye);
        if (d < best && world.staticWorld().lineOfSight(eye, c)) {
            best = d;
            target = &e;
        }
    }
    if (target) {
        const Vec3 to = target->bounds().center() - eye;
        cmd.move.yaw = std::atan2(to.y, to.x);
        cmd.pitch = std::atan2(to.z, lengthXY(to));
        // Pulse the trigger so semi-automatic weapons fire too.
        cmd.fireHeld = true;
        cmd.firePressed = !hadTarget_ || (static_cast<int>(world.time() * 20.0) % 2 == 0);
        hadTarget_ = true;
        stuckTime_ = 0;
        lastPosition_ = me.position;
        return cmd;
    }
    hadTarget_ = false;

    // 2. Otherwise head for the current objective.
    Vec3 goal = me.position;
    bool haveGoal = false;
    if (const ObjectiveDef* o = world.mission().currentObjective()) {
        if (o->type == ObjectiveType::ReachArea || o->type == ObjectiveType::Interact) {
            goal = o->area.center();
            haveGoal = true;
            if (o->type == ObjectiveType::Interact && o->area.contains(me.position)) cmd.interact = true;
        } else {
            // Defeat objective with nothing visible: walk to the nearest live
            // match, or to any live enemy if no match is left.
            float nearest = 1e30f;
            bool anyMatch = false;
            for (const Enemy& e : world.enemies()) {
                anyMatch = anyMatch || (e.health.alive() && (o->targetTag.empty() || e.def.tag == o->targetTag));
            }
            for (const Enemy& e : world.enemies()) {
                if (!e.health.alive() || (anyMatch && !o->targetTag.empty() && e.def.tag != o->targetTag)) continue;
                const float d = length(e.position - me.position);
                if (d < nearest) {
                    nearest = d;
                    goal = e.position;
                    haveGoal = true;
                }
            }
        }
    }
    if (!haveGoal) return cmd;

    // Follow a grid path toward the goal; replan when the goal moves or
    // periodically (enemies walk around).
    replanTimer_ -= dt;
    if (path_.empty() || length(goal - pathGoal_) > 1.0f || replanTimer_ <= 0.0f) {
        path_ = world.navGrid().findPath(me.position, goal);
        pathGoal_ = goal;
        replanTimer_ = 1.0f;
    }
    while (!path_.empty() && lengthXY(path_.front() - me.position) < 0.45f) path_.erase(path_.begin());
    const Vec3 waypoint = path_.empty() ? goal : path_.front();

    const Vec3 to = waypoint - me.position;
    if (lengthXY(to) > 0.2f || lengthXY(goal - me.position) > 0.3f) {
        cmd.move.yaw = std::atan2(to.y, to.x);
        cmd.move.forward = 1;
        cmd.move.sprint = path_.size() > 12;
    }
    // Jump up onto the next ledge.
    if (me.grounded && waypoint.z > me.position.z + 0.25f && lengthXY(to) < 1.3f) cmd.move.jump = true;

    // Stuck fallback: jump, then side-step briefly and replan.
    const float moved = lengthXY(me.position - lastPosition_);
    lastPosition_ = me.position;
    if (cmd.move.forward > 0 && moved < 0.5f * dt * me.settings.walkSpeed) stuckTime_ += dt;
    else stuckTime_ = 0;
    if (stuckTime_ > 0.2f && me.grounded) cmd.move.jump = true;
    if (stuckTime_ > 1.0f && sidestepTime_ <= 0) {
        sidestepTime_ = 0.5f;
        sidestepDir_ = -sidestepDir_;
        stuckTime_ = 0;
        replanTimer_ = 0;
    }
    if (sidestepTime_ > 0) {
        sidestepTime_ -= dt;
        cmd.move.right = sidestepDir_;
    }
    return cmd;
}

}  // namespace pb::game
