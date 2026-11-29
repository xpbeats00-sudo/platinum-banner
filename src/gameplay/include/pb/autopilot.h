// Platinum Banner - scripted test driver.
//
// Plays a level through the same PlayerCommand interface as a human: shoots
// the nearest visible enemy, otherwise walks toward the current objective,
// jumping or side-stepping when blocked. Used by automated tests of the
// simulation and of the native executable; it is not an AI opponent.
#pragma once

#include <vector>

#include "pb/world.h"

namespace pb::game {

class Autopilot {
public:
    PlayerCommand think(const GameWorld& world, float dt);

private:
    std::vector<Vec3> path_;
    Vec3 pathGoal_{1e9f, 1e9f, 1e9f};
    float replanTimer_ = 0;
    Vec3 lastPosition_;
    float stuckTime_ = 0;
    float sidestepTime_ = 0;
    float sidestepDir_ = 1;
    bool hadTarget_ = false;
};

}  // namespace pb::game
