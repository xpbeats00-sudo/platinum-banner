// Platinum Banner - plain-text level description (original format).
//
// One statement per line; '#' starts a comment. Coordinates are metres,
// right-handed, +Z up. Boxes are given by centre and full size.
//
//   name <text>
//   spawn <x> <y> <z> <yaw_degrees>
//   box <cx> <cy> <cz> <sx> <sy> <sz> <r> <g> <b> [grid|checker|plain]
//   enemy <def_id> <x> <y> <z>
//   weapon <def_id>                       (player loadout, in slot order)
//   mission <id> <name>
//   reach <cx> <cy> <cz> <sx> <sy> <sz> <text>
//   defeat <count> <tag> <text>
//   interact <id> <cx> <cy> <cz> <sx> <sy> <sz> <text>
//
// This is a stand-in until real world data can be decoded; levels written in
// it are placeholder content.
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "pb/collision.h"
#include "pb/mission.h"

namespace pb::game {

enum class Material { Plain, Grid, Checker };

struct LevelBox {
    Aabb box;
    Vec3 color{0.6f, 0.6f, 0.6f};
    Material material = Material::Grid;
};

struct LevelEnemy {
    std::string defId;
    Vec3 position;
};

struct LevelDef {
    std::string name;
    Vec3 spawn;
    float spawnYaw = 0;  // radians
    std::vector<LevelBox> boxes;
    std::vector<LevelEnemy> enemies;
    std::vector<std::string> weapons;
    MissionDef mission;
};

// Returns false and sets `error` ("line N: ...") on the first bad statement.
bool parseLevel(std::string_view text, LevelDef& out, std::string& error);

}  // namespace pb::game
