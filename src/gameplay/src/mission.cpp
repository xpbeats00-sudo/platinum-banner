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
    killsByTag_.clear();
    totalKills_ = 0;
    status_ = def_.objectives.empty() ? MissionStatus::Completed : MissionStatus::Active;
}

int MissionState::kills(const std::string& tag) const {
    if (tag.empty()) return totalKills_;
    const auto it = killsByTag_.find(tag);
    return it == killsByTag_.end() ? 0 : it->second;
}

void MissionState::settle() {
    while (const ObjectiveDef* o = currentObjective()) {
        if (o->type != ObjectiveType::DefeatEnemies) break;
        progress_ = std::min(kills(o->targetTag), o->count);
        if (progress_ < o->count) break;
        ++index_;
        progress_ = 0;
        if (static_cast<std::size_t>(index_) >= def_.objectives.size()) status_ = MissionStatus::Completed;
    }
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
    else settle();
    return true;
}

bool MissionState::notifyPlayerPosition(Vec3 feet) {
    const ObjectiveDef* o = currentObjective();
    if (!o || o->type != ObjectiveType::ReachArea) return false;
    return o->area.contains(feet) ? advance() : false;
}

bool MissionState::notifyEnemyDefeated(const std::string& tag) {
    if (status_ != MissionStatus::Active) return false;
    ++killsByTag_[tag];
    ++totalKills_;
    const ObjectiveDef* o = currentObjective();
    if (!o || o->type != ObjectiveType::DefeatEnemies) return false;
    const int before = index_;
    settle();
    return index_ != before;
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

void MissionState::restore(int objectiveIndex, const std::map<std::string, int>& killsByTag) {
    if (status_ == MissionStatus::NotStarted) return;
    const int n = static_cast<int>(def_.objectives.size());
    killsByTag_ = killsByTag;
    totalKills_ = 0;
    for (const auto& [tag, k] : killsByTag_) totalKills_ += k;
    index_ = std::clamp(objectiveIndex, 0, n);
    progress_ = 0;
    status_ = index_ >= n ? MissionStatus::Completed : MissionStatus::Active;
    settle();
}

}  // namespace pb::game
