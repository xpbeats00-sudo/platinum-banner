// Platinum Banner - game world: runs one level on the fixed simulation step.
//
// Owns the static geometry, the player (controller, health, loadout), enemies
// and the mission, and resolves hitscan fire. Rendering, input devices and
// files stay outside: the native layer turns input into PlayerCommands and
// reads the world back to draw it.
#pragma once

#include <string>
#include <vector>

#include "pb/ai.h"
#include "pb/character.h"
#include "pb/combat.h"
#include "pb/level.h"
#include "pb/mission.h"
#include "pb/navigation.h"
#include "pb/save_data.h"

namespace pb::game {

struct PlayerCommand {
    MoveIntent move;    // move.yaw is the facing used for movement
    float pitch = 0;    // aim pitch, radians
    bool fireHeld = false;
    bool firePressed = false;
    bool reload = false;
    bool nextWeapon = false;
    int selectWeapon = -1;  // slot index, or -1
    bool interact = false;
};

struct GameEvent {
    enum class Type { Shot, Hit, Kill, PlayerDamaged, PlayerDied, PlayerRespawned,
                      ObjectiveCompleted, MissionCompleted, Reload, WeaponSwitched };
    Type type;
    std::string text;
    Vec3 position;
};

struct Impact {
    Vec3 position;
    float age = 0;
    bool hitEnemy = false;
};

struct Definitions {
    std::vector<WeaponDef> weapons;
    std::vector<EnemyDef> enemies;
};

class GameWorld {
public:
    static constexpr float kRespawnSeconds = 3.0f;
    static constexpr float kImpactLifetime = 0.35f;

    // Builds the world from a level. Returns false (with reason) if the level
    // references an undefined weapon or enemy.
    bool load(const LevelDef& level, const Definitions& defs, std::string& error);

    void step(float dt, const PlayerCommand& cmd);
    std::vector<GameEvent> takeEvents();

    // Save / restore the player's progress in this level.
    persist::SaveData captureSave() const;
    bool applySave(const persist::SaveData& save, std::string& error);

    const LevelDef& level() const { return level_; }
    const StaticWorld& staticWorld() const { return static_; }
    // Walkable-floor grid for the player-sized agent, built on load.
    const NavGrid& navGrid() const { return nav_; }
    const CharacterController& player() const { return player_; }
    CharacterController& player() { return player_; }
    const Health& playerHealth() const { return playerHealth_; }
    const Loadout& loadout() const { return loadout_; }
    const std::vector<Enemy>& enemies() const { return enemies_; }
    const MissionState& mission() const { return mission_; }
    const std::vector<Impact>& impacts() const { return impacts_; }
    float yaw() const { return yaw_; }
    float pitch() const { return pitch_; }
    double time() const { return time_; }
    float respawnRemaining() const { return respawnTimer_; }
    std::size_t aliveEnemies() const;

private:
    void fire(int pellets);
    void respawnPlayer();
    void emit(GameEvent::Type t, std::string text, Vec3 pos = {});

    LevelDef level_;
    Definitions defs_;
    StaticWorld static_;
    NavGrid nav_;
    CharacterController player_;
    Health playerHealth_;
    Loadout loadout_;
    std::vector<Enemy> enemies_;
    MissionState mission_;
    std::vector<Impact> impacts_;
    std::vector<GameEvent> events_;
    Rng rng_;
    float yaw_ = 0;
    float pitch_ = 0;
    float respawnTimer_ = 0;
    double time_ = 0;
};

}  // namespace pb::game
