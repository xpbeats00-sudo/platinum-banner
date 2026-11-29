// Platinum Banner - mission and objective framework (original implementation).
//
// A mission is an ordered list of objectives; the state advances on events
// reported by the world. Mission content in data/ is placeholder test content.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "pb/collision.h"

namespace pb::game {

enum class ObjectiveType { ReachArea, DefeatEnemies, Interact };

struct ObjectiveDef {
    ObjectiveType type = ObjectiveType::ReachArea;
    std::string text;
    Aabb area;               // ReachArea, and Interact (where the interactable is)
    int count = 1;           // DefeatEnemies
    std::string targetTag;   // DefeatEnemies: enemy tag; Interact: interactable id
};

struct MissionDef {
    std::string id;
    std::string name;
    std::vector<ObjectiveDef> objectives;
};

enum class MissionStatus { NotStarted, Active, Completed, Failed };
const char* toString(MissionStatus s);

class MissionState {
public:
    void start(const MissionDef& def);
    void reset() { *this = MissionState{}; }

    // Events. Each returns true if it completed the current objective.
    bool notifyPlayerPosition(Vec3 feet);
    // Kills are counted per tag from mission start, so enemies defeated before
    // a defeat objective becomes current still count toward it.
    bool notifyEnemyDefeated(const std::string& tag);
    // `playerFeet` must be inside the objective's area for the interaction to count.
    bool notifyInteract(const std::string& id, Vec3 playerFeet);
    void fail();

    MissionStatus status() const { return status_; }
    const MissionDef& def() const { return def_; }
    int objectiveIndex() const { return index_; }
    int progress() const { return progress_; }
    const ObjectiveDef* currentObjective() const;
    // "Defeat enemies (2/5)" style line for the HUD; empty when not active.
    std::string objectiveLine() const;
    // Restores a saved position in the objective list (clamped) and the kill
    // tallies that defeat objectives read.
    void restore(int objectiveIndex, const std::map<std::string, int>& killsByTag);
    int kills(const std::string& tag) const;

private:
    bool advance();
    // Completes any defeat objectives already satisfied by earlier kills.
    void settle();
    MissionDef def_;
    std::map<std::string, int> killsByTag_;
    int totalKills_ = 0;
    MissionStatus status_ = MissionStatus::NotStarted;
    int index_ = 0;
    int progress_ = 0;
};

}  // namespace pb::game
