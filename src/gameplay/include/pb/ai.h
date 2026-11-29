// Platinum Banner - enemy framework (original implementation).
//
// A small state machine (idle -> chase -> attack, with a search phase after
// losing sight) driven by line of sight against static geometry. Enemy
// definitions are data; the bundled ones are generic test targets.
#pragma once

#include <span>
#include <string>
#include <vector>

#include "pb/collision.h"
#include "pb/combat.h"
#include "pb/config.h"
#include "pb/navigation.h"

namespace pb::game {

struct EnemyDef {
    std::string id;
    std::string name;
    float maxHealth = 60;
    float moveSpeed = 3.5f;
    float sightRange = 30;
    float attackRange = 14;
    float attackDamage = 6;
    float attackInterval = 1.2f;
    float searchSeconds = 4.0f;  // keep moving to the last seen point this long
    float jumpSpeed = 6.2f;      // used to climb ledges on a navigation path
    Vec3 halfExtents{0.4f, 0.4f, 0.9f};
    std::string tag = "enemy";   // used by mission objectives
};

std::vector<EnemyDef> loadEnemyDefs(const Config& config);

enum class AiState { Idle, Chase, Search, Attack, Dead };
const char* toString(AiState s);

struct Enemy {
    EnemyDef def;
    Vec3 position;  // feet
    Vec3 velocity;
    float yaw = 0;
    Health health;
    AiState state = AiState::Idle;
    float attackCooldown = 0;
    float searchRemaining = 0;
    Vec3 lastSeenTarget;
    bool grounded = false;
    Vec3 previousPosition;  // position before the last update (render interpolation)

    // Navigation state (used when a NavGrid is supplied).
    std::vector<Vec3> path;
    std::size_t pathIndex = 0;
    Vec3 pathGoal;
    float repathTimer = 0;
    float stuckTime = 0;

    Aabb bounds() const {
        return {{position.x - def.halfExtents.x, position.y - def.halfExtents.y, position.z},
                {position.x + def.halfExtents.x, position.y + def.halfExtents.y, position.z + def.halfExtents.z * 2}};
    }
    Vec3 eyePosition() const { return position + Vec3{0, 0, def.halfExtents.z * 1.7f}; }
};

Enemy spawnEnemy(const EnemyDef& def, Vec3 feet);

struct AiTarget {
    Vec3 eye;
    Vec3 feet;
    bool alive = true;
};

// Advances one enemy. Returns the damage it dealt to the target this step.
// With a valid `nav`, an enemy that is chasing or searching follows an A*
// path to its goal (replanned periodically or when the goal moves) and jumps
// up ledges on the way; without one it walks straight at the goal.
float updateEnemy(Enemy& e, float dt, const AiTarget& target, const StaticWorld& world, float gravity = 19.6f,
                  const NavGrid* nav = nullptr);

// Index of the nearest candidate within `range` that `from` can see, or -1.
int selectTarget(Vec3 from, std::span<const AiTarget> candidates, float range, const StaticWorld& world);

}  // namespace pb::game
