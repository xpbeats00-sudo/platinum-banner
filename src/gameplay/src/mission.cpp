#include "pb/mission.h"

#include <algorithm>
#include <format>

namespace pb::game {

const char* toString(MissionStatus s) {
    switch (s) {
        case MissionStatus::NotStarted: return "not started";
        case MissionStatus::Active: return "active";
        case MissionStatus::Completed: return "completed";
        case MissionStatus::Failed: return "failed";
    }
    return "?";
}

void MissionState::start(const MissionDef& def) {
    def_ = def;
    index_ = 0;
    progress_ = 0;
    status_ = def_.objectives.empty() ? MissionStatus::Completed : MissionStatus::Active;
}

const ObjectiveDef* MissionState::currentObjective() const {
    if (status_ != MissionStatus::Active || index_ < 0 || static_cast<std::size_t>(index_) >= def_.objectives.size()) {
        return nullptr;
    }
    return &def_.objectives[static_cast<std::size_t>(index_)];
}

bool MissionState::advance() {
    ++index_;
    progress_ = 0;
    if (static_cast<std::size_t>(index_) >= def_.objectives.size()) status_ = MissionStatus::Completed;
    return true;
}

bool MissionState::notifyPlayerPosition(Vec3 feet) {
    const ObjectiveDef* o = currentObjective();
    if (!o || o->type != ObjectiveType::ReachArea) return false;
    return o->area.contains(feet) ? advance() : false;
}

bool MissionState::notifyEnemyDefeated(const std::string& tag) {
    const ObjectiveDef* o = currentObjective();
    if (!o || o->type != ObjectiveType::DefeatEnemies) return false;
    if (!o->targetTag.empty() && o->targetTag != tag) return false;
    if (++progress_ >= o->count) return advance();
    return false;
}

bool MissionState::notifyInteract(const std::string& id, Vec3 feet) {
    const ObjectiveDef* o = currentObjective();
    if (!o || o->type != ObjectiveType::Interact || o->targetTag != id) return false;
    return o->area.contains(feet) ? advance() : false;
}

void MissionState::fail() {
    if (status_ == MissionStatus::Active) status_ = MissionStatus::Failed;
}

std::string MissionState::objectiveLine() const {
    const ObjectiveDef* o = currentObjective();
    if (!o) return {};
    if (o->type == ObjectiveType::DefeatEnemies) return std::format("{} ({}/{})", o->text, progress_, o->count);
    return o->text;
}

void MissionState::restore(int objectiveIndex, int progress) {
    if (status_ == MissionStatus::NotStarted) return;
    const int n = static_cast<int>(def_.objectives.size());
    index_ = std::clamp(objectiveIndex, 0, n);
    progress_ = std::max(0, progress);
    status_ = index_ >= n ? MissionStatus::Completed : MissionStatus::Active;
}

}  // namespace pb::game
