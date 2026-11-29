#include "pb/ai.h"

#include <algorithm>
#include <cmath>

namespace pb::game {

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
    e.health = {def.maxHealth, def.maxHealth};
    e.lastSeenTarget = feet;
    return e;
}

float updateEnemy(Enemy& e, float dt, const AiTarget& target, const StaticWorld& world, float gravity) {
    if (!e.health.alive()) {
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
    if (e.state == AiState::Chase || e.state == AiState::Search) {
        const Vec3 goal = e.lastSeenTarget - e.position;
        const float gd = lengthXY(goal);
        if (gd > 0.5f) wish = Vec3{goal.x / gd, goal.y / gd, 0} * e.def.moveSpeed;
    }
    if (sees) e.yaw = std::atan2(toTarget.y, toTarget.x);
    e.velocity.x = wish.x;
    e.velocity.y = wish.y;
    e.velocity.z -= gravity * dt;
    const MoveResult r = world.moveAndSlide(e.bounds(), e.velocity * dt);
    e.position += r.moved;
    if (r.hitFloor || r.hitCeiling) e.velocity.z = 0;
    e.grounded = r.hitFloor;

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
