#include "pb/world.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <map>

namespace pb::game {
namespace {

template <class T>
const T* findById(const std::vector<T>& defs, const std::string& id) {
    for (const T& d : defs) {
        if (d.id == id) return &d;
    }
    return nullptr;
}

}  // namespace

bool GameWorld::load(const LevelDef& level, const Definitions& defs, std::string& error) {
    *this = GameWorld{};
    level_ = level;
    defs_ = defs;
    Aabb extent = level.boxes.front().box;
    for (const LevelBox& b : level.boxes) {
        static_.add(b.box);
        extent.min = {std::min(extent.min.x, b.box.min.x), std::min(extent.min.y, b.box.min.y), std::min(extent.min.z, b.box.min.z)};
        extent.max = {std::max(extent.max.x, b.box.max.x), std::max(extent.max.y, b.box.max.y), std::max(extent.max.z, b.box.max.z)};
    }
    NavSettings nav;
    nav.agentRadius = player_.settings.radius;
    nav.agentHeight = player_.settings.standHeight;
    // Highest ledge a jump reliably clears, with margin for the body's box.
    nav.maxStepUp = 0.9f * player_.settings.jumpSpeed * player_.settings.jumpSpeed / (2.0f * player_.settings.gravity);
    nav_.build(static_, extent, nav);
    for (const std::string& id : level.weapons) {
        const WeaponDef* w = findById(defs.weapons, id);
        if (!w) {
            error = std::format("level uses undefined weapon '{}'", id);
            return false;
        }
        loadout_.add(Weapon(*w));
    }
    for (const LevelEnemy& le : level.enemies) {
        const EnemyDef* d = findById(defs.enemies, le.defId);
        if (!d) {
            error = std::format("level uses undefined enemy '{}'", le.defId);
            return false;
        }
        enemies_.push_back(spawnEnemy(*d, le.position));
    }
    respawnPlayer();
    mission_.start(level.mission);
    return true;
}

void GameWorld::respawnPlayer() {
    player_.teleport(level_.spawn);
    player_.crouched = false;
    yaw_ = level_.spawnYaw;
    pitch_ = 0;
    playerHealth_ = {100, 100};
    respawnTimer_ = 0;
}

void GameWorld::emit(GameEvent::Type t, std::string text, Vec3 pos) {
    events_.push_back({t, std::move(text), pos});
}

std::vector<GameEvent> GameWorld::takeEvents() {
    std::vector<GameEvent> out;
    out.swap(events_);
    return out;
}

std::size_t GameWorld::aliveEnemies() const {
    return static_cast<std::size_t>(std::count_if(enemies_.begin(), enemies_.end(),
                                                  [](const Enemy& e) { return e.health.alive(); }));
}

void GameWorld::fire(int pellets) {
    const WeaponDef& def = loadout_.active().def();
    const Vec3 origin = player_.eyePosition();
    const Vec3 aim = lookDirection(yaw_, pitch_);
    emit(GameEvent::Type::Shot, def.name, origin);
    for (int p = 0; p < pellets; ++p) {
        const Vec3 dir = spreadDirection(aim, radians(def.spreadDegrees), rng_);
        const auto wall = static_.raycast(origin, dir, def.range);
        float best = wall ? wall->distance : def.range;
        int hitEnemy = -1;
        for (std::size_t i = 0; i < enemies_.size(); ++i) {
            if (!enemies_[i].health.alive()) continue;
            const auto h = raycastAabb(origin, dir, best, enemies_[i].bounds());
            if (h && h->distance < best) {
                best = h->distance;
                hitEnemy = static_cast<int>(i);
            }
        }
        const Vec3 point = origin + dir * best;
        if (hitEnemy >= 0) {
            Enemy& e = enemies_[static_cast<std::size_t>(hitEnemy)];
            e.health.apply(def.damage);
            // Being shot alerts an idle enemy.
            if (e.state == AiState::Idle) {
                e.state = AiState::Search;
                e.searchRemaining = e.def.searchSeconds;
                e.lastSeenTarget = player_.position;
            }
            impacts_.push_back({point, 0, true});
            emit(GameEvent::Type::Hit, e.def.name, point);
            if (!e.health.alive()) {
                e.state = AiState::Dead;
                emit(GameEvent::Type::Kill, e.def.name, point);
                if (mission_.notifyEnemyDefeated(e.def.tag)) {
                    emit(GameEvent::Type::ObjectiveCompleted, "objective complete", point);
                }
            }
        } else if (wall) {
            impacts_.push_back({point, 0, false});
        }
    }
}

void GameWorld::step(float dt, const PlayerCommand& cmd) {
    if (dt <= 0.0f) return;
    time_ += dt;
    for (Impact& i : impacts_) i.age += dt;
    std::erase_if(impacts_, [](const Impact& i) { return i.age > kImpactLifetime; });

    const MissionStatus before = mission_.status();

    if (!playerHealth_.alive()) {
        respawnTimer_ -= dt;
        if (respawnTimer_ <= 0.0f) {
            respawnPlayer();
            emit(GameEvent::Type::PlayerRespawned, "respawned", player_.position);
        }
    } else {
        yaw_ = cmd.move.yaw;
        pitch_ = std::clamp(cmd.pitch, radians(-89.0f), radians(89.0f));

        if (!loadout_.empty()) {
            const int prev = loadout_.activeIndex();
            if (cmd.selectWeapon >= 0) loadout_.select(cmd.selectWeapon);
            else if (cmd.nextWeapon) loadout_.next();
            if (loadout_.activeIndex() != prev) emit(GameEvent::Type::WeaponSwitched, loadout_.active().def().name);
            if (cmd.reload && loadout_.active().startReload()) emit(GameEvent::Type::Reload, loadout_.active().def().name);
        }

        player_.step(dt, cmd.move, static_);
        // Falling out of the level counts as death.
        if (player_.position.z < -50.0f) playerHealth_.apply(playerHealth_.current);

        if (mission_.notifyPlayerPosition(player_.position)) {
            emit(GameEvent::Type::ObjectiveCompleted, "objective complete", player_.position);
        }
        if (cmd.interact) {
            if (const ObjectiveDef* o = mission_.currentObjective(); o && o->type == ObjectiveType::Interact) {
                if (mission_.notifyInteract(o->targetTag, player_.position)) {
                    emit(GameEvent::Type::ObjectiveCompleted, "objective complete", player_.position);
                }
            }
        }

        if (!loadout_.empty()) {
            const bool wasReloading = loadout_.active().reloading();
            loadout_.update(dt);
            const int pellets = loadout_.active().tryFire(cmd.fireHeld, cmd.firePressed);
            if (!wasReloading && loadout_.active().reloading()) emit(GameEvent::Type::Reload, loadout_.active().def().name);
            if (pellets > 0) fire(pellets);
        }
    }

    const AiTarget target{player_.eyePosition(), player_.position, playerHealth_.alive()};
    for (Enemy& e : enemies_) {
        const float dmg = updateEnemy(e, dt, target, static_, player_.settings.gravity, &nav_);
        if (dmg > 0.0f && playerHealth_.alive()) {
            playerHealth_.apply(dmg);
            emit(GameEvent::Type::PlayerDamaged, e.def.name, e.eyePosition());
            if (!playerHealth_.alive()) {
                respawnTimer_ = kRespawnSeconds;
                emit(GameEvent::Type::PlayerDied, std::format("defeated by {}", e.def.name), player_.position);
            }
        }
    }
    if (!playerHealth_.alive() && respawnTimer_ <= 0.0f) respawnTimer_ = kRespawnSeconds;

    if (before != MissionStatus::Completed && mission_.status() == MissionStatus::Completed) {
        emit(GameEvent::Type::MissionCompleted, mission_.def().name, player_.position);
    }
}

persist::SaveData GameWorld::captureSave() const {
    persist::SaveData s;
    s.levelId = level_.mission.id.empty() ? level_.name : level_.mission.id;
    s.position[0] = player_.position.x;
    s.position[1] = player_.position.y;
    s.position[2] = player_.position.z;
    s.yaw = yaw_;
    s.pitch = pitch_;
    s.health = playerHealth_.current;
    s.activeWeapon = loadout_.empty() ? 0 : loadout_.activeIndex();
    for (std::size_t i = 0; i < loadout_.size(); ++i) {
        const Weapon& w = loadout_.at(i);
        s.weapons.push_back({w.def().id, w.magazine(), w.reserve()});
    }
    s.missionId = mission_.def().id;
    s.missionStatus = toString(mission_.status());
    s.objectiveIndex = mission_.objectiveIndex();
    s.objectiveProgress = mission_.progress();
    for (std::size_t i = 0; i < enemies_.size(); ++i) {
        if (!enemies_[i].health.alive()) s.defeatedEnemies.push_back(static_cast<int>(i));
    }
    if (mission_.status() == MissionStatus::Completed) s.completedMissions.push_back(mission_.def().id);
    s.playSeconds = time_;
    return s;
}

bool GameWorld::applySave(const persist::SaveData& s, std::string& error) {
    if (s.missionId != mission_.def().id) {
        error = std::format("save is for mission '{}', this level runs '{}'", s.missionId, mission_.def().id);
        return false;
    }
    player_.teleport({s.position[0], s.position[1], s.position[2]});
    yaw_ = s.yaw;
    pitch_ = s.pitch;
    playerHealth_.current = std::clamp(s.health, 1.0f, playerHealth_.max);
    for (const persist::WeaponSave& ws : s.weapons) {
        for (std::size_t i = 0; i < loadout_.size(); ++i) {
            if (loadout_.at(i).def().id == ws.id) loadout_.at(i).setAmmo(ws.magazine, ws.reserve);
        }
    }
    if (!loadout_.empty()) loadout_.select(std::clamp(s.activeWeapon, 0, static_cast<int>(loadout_.size()) - 1));
    for (Enemy& e : enemies_) e = spawnEnemy(e.def, e.position);  // reset, then mark defeated
    for (std::size_t i = 0; i < level_.enemies.size() && i < enemies_.size(); ++i) {
        enemies_[i].position = enemies_[i].previousPosition = level_.enemies[i].position;
    }
    for (int idx : s.defeatedEnemies) {
        if (idx >= 0 && static_cast<std::size_t>(idx) < enemies_.size()) {
            Enemy& e = enemies_[static_cast<std::size_t>(idx)];
            e.health.current = 0;
            e.state = AiState::Dead;
        }
    }
    std::map<std::string, int> kills;
    for (const Enemy& e : enemies_) {
        if (!e.health.alive()) ++kills[e.def.tag];
    }
    mission_.start(level_.mission);
    mission_.restore(s.objectiveIndex, kills);
    time_ = s.playSeconds;
    impacts_.clear();
    events_.clear();
    return true;
}

}  // namespace pb::game
