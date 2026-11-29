#include "pb/ai.h"

#include <algorithm>
#include <cmath>

namespace pb::game {
namespace {

constexpr float kRepathSeconds = 0.5f;
constexpr float kWaypointRadius = 0.35f;
constexpr float kLedgeRise = 0.3f;   // a waypoint this much higher needs a jump
constexpr float kJumpReach = 1.1f;   // horizontal distance at which to take off
constexpr float kStuckSeconds = 0.6f;

}  // namespace

const char* toString(AiState s) {
    switch (s) {
        case AiState::Idle: return "idle";
        case AiState::Chase: return "chase";
        case AiState::Search: return "search";
        case AiState::Attack: return "attack";
        case AiState::Dead: return "dead";
    }
    return "?";
}

std::vector<EnemyDef> loadEnemyDefs(const Config& c) {
    std::vector<EnemyDef> out;
    for (const auto& [key, value] : c.values()) {
        constexpr std::string_view prefix = "enemy.";
        if (key.rfind(prefix, 0) != 0) continue;
        const std::string rest = key.substr(prefix.size());
        const auto dot = rest.find('.');
        if (dot == std::string::npos || rest.substr(dot + 1) != "name") continue;
        const std::string id = rest.substr(0, dot);
        const std::string p = "enemy." + id + ".";
        EnemyDef d;
        d.id = id;
        d.name = value;
        d.maxHealth = c.getFloat(p + "health", d.maxHealth);
        d.moveSpeed = c.getFloat(p + "move_speed", d.moveSpeed);
        d.sightRange = c.getFloat(p + "sight_range", d.sightRange);
        d.attackRange = c.getFloat(p + "attack_range", d.attackRange);
        d.attackDamage = c.getFloat(p + "attack_damage", d.attackDamage);
        d.attackInterval = c.getFloat(p + "attack_interval", d.attackInterval);
        d.searchSeconds = c.getFloat(p + "search_seconds", d.searchSeconds);
        d.jumpSpeed = c.getFloat(p + "jump_speed", d.jumpSpeed);
        d.halfExtents.x = d.halfExtents.y = c.getFloat(p + "radius", d.halfExtents.x);
        d.halfExtents.z = c.getFloat(p + "height", d.halfExtents.z * 2) * 0.5f;
        d.tag = c.getString(p + "tag", d.tag);
        out.push_back(d);
    }
    return out;
}

Enemy spawnEnemy(const EnemyDef& def, Vec3 feet) {
    Enemy e;
    e.def = def;
    e.position = feet;
    e.previousPosition = feet;
    e.health = {def.maxHealth, def.maxHealth};
    e.lastSeenTarget = feet;
    return e;
}

float updateEnemy(Enemy& e, float dt, const AiTarget& target, const StaticWorld& world, float gravity,
                  const NavGrid* nav) {
    if (!e.health.alive()) {
        e.previousPosition = e.position;
        e.state = AiState::Dead;
        return 0.0f;
    }
    e.attackCooldown = std::max(0.0f, e.attackCooldown - dt);

    const Vec3 toTarget = target.feet - e.position;
    const float dist = lengthXY(toTarget);
    const bool sees = target.alive && dist <= e.def.sightRange && world.lineOfSight(e.eyePosition(), target.eye);
    if (sees) e.lastSeenTarget = target.feet;

    // Transitions.
    switch (e.state) {
        case AiState::Idle:
            if (sees) e.state = AiState::Chase;
            break;
        case AiState::Chase:
            if (!sees) {
                e.state = AiState::Search;
                e.searchRemaining = e.def.searchSeconds;
            } else if (dist <= e.def.attackRange) {
                e.state = AiState::Attack;
            }
            break;
        case AiState::Search:
            e.searchRemaining -= dt;
            if (sees) e.state = AiState::Chase;
            else if (e.searchRemaining <= 0.0f || !target.alive) e.state = AiState::Idle;
            break;
        case AiState::Attack:
            if (!sees) {
                e.state = AiState::Search;
                e.searchRemaining = e.def.searchSeconds;
            } else if (dist > e.def.attackRange * 1.25f) {
                e.state = AiState::Chase;
            }
            break;
        case AiState::Dead:
            break;
    }

    // Movement.
    Vec3 wish;
    const bool moving = e.state == AiState::Chase || e.state == AiState::Search;
    if (!moving) {
        e.path.clear();
        e.stuckTime = 0;
    } else if (lengthXY(e.lastSeenTarget - e.position) > 0.5f) {
        Vec3 steer = e.lastSeenTarget;
        if (nav && nav->valid()) {
            e.repathTimer -= dt;
            if (e.path.empty() || e.repathTimer <= 0.0f || lengthXY(e.pathGoal - e.lastSeenTarget) > 1.0f) {
                e.path = nav->findPath(e.position, e.lastSeenTarget);
                e.pathIndex = 0;
                e.pathGoal = e.lastSeenTarget;
                e.repathTimer = kRepathSeconds;
            }
            while (e.pathIndex < e.path.size() && lengthXY(e.path[e.pathIndex] - e.position) < kWaypointRadius) {
                ++e.pathIndex;
            }
            // The last waypoint is a cell centre; finish by walking to the goal itself.
            if (e.pathIndex + 1 < e.path.size()) steer = e.path[e.pathIndex];
            else if (e.pathIndex < e.path.size() && e.path[e.pathIndex].z > e.position.z + kLedgeRise) {
                steer = e.path[e.pathIndex];
            }
        }
        const Vec3 d = steer - e.position;
        const float len = lengthXY(d);
        if (len > 1e-4f) wish = Vec3{d.x / len, d.y / len, 0} * e.def.moveSpeed;
        // Climb a ledge on the way: jump when close to a higher waypoint.
        if (e.grounded && steer.z > e.position.z + kLedgeRise && len < kJumpReach) e.velocity.z = e.def.jumpSpeed;
    }
    if (sees) e.yaw = std::atan2(toTarget.y, toTarget.x);
    else if (lengthXY(wish) > 0.0f) e.yaw = std::atan2(wish.y, wish.x);
    e.velocity.x = wish.x;
    e.velocity.y = wish.y;
    e.velocity.z -= gravity * dt;
    e.previousPosition = e.position;
    const MoveResult r = world.moveAndSlide(e.bounds(), e.velocity * dt);
    e.position += r.moved;
    if (r.hitFloor || (r.hitCeiling && e.velocity.z > 0)) e.velocity.z = 0;
    e.grounded = r.hitFloor;

    // Stuck against something the plan did not foresee: replan soon.
    const float wanted = lengthXY(wish) * dt;
    if (wanted > 0.0f && lengthXY(r.moved) < wanted * 0.25f) {
        e.stuckTime += dt;
        if (e.stuckTime > kStuckSeconds) {
            e.repathTimer = 0;
            e.stuckTime = 0;
        }
    } else {
        e.stuckTime = 0;
    }

    // Attack.
    if (e.state == AiState::Attack && sees && e.attackCooldown <= 0.0f) {
        e.attackCooldown = e.def.attackInterval;
        return e.def.attackDamage;
    }
    return 0.0f;
}

int selectTarget(Vec3 from, std::span<const AiTarget> candidates, float range, const StaticWorld& world) {
    int best = -1;
    float bestDist = range;
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        const AiTarget& t = candidates[i];
        if (!t.alive) continue;
        const float d = length(t.eye - from);
        if (d <= bestDist && world.lineOfSight(from, t.eye)) {
            best = static_cast<int>(i);
            bestDist = d;
        }
    }
    return best;
}

}  // namespace pb::game
