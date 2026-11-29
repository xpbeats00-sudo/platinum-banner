// Platinum Banner - grid navigation over static box geometry (original).
//
// The level's floor area is sampled on a regular grid. A cell is walkable
// where an agent box fits standing on the highest surface under the cell's
// centre. Neighbouring cells connect if the step up is jumpable and the drop
// is not too far. A* finds paths over the resulting graph.
#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "pb/collision.h"

namespace pb::game {

struct NavSettings {
    float cellSize = 0.5f;
    float agentRadius = 0.35f;
    float agentHeight = 1.8f;
    float maxStepUp = 0.85f;   // reachable by a jump
    float maxDrop = 4.0f;
};

class NavGrid {
public:
    // Samples the floor inside `bounds` (x/y extents; z range is searched).
    void build(const StaticWorld& world, const Aabb& bounds, const NavSettings& settings = {});

    bool valid() const { return width_ > 0; }
    int width() const { return width_; }
    int height() const { return height_; }
    std::size_t walkableCells() const;
    // Height of the walkable surface at a world position, if walkable.
    std::optional<float> groundAt(Vec3 p) const;

    // Path of cell-centre waypoints (with surface heights) from start to goal,
    // excluding the start cell. Empty if either end is unwalkable or no path
    // exists. `start`/`goal` snap to the nearest walkable cell within 1.5 m.
    std::vector<Vec3> findPath(Vec3 start, Vec3 goal) const;

private:
    struct Cell {
        bool walkable = false;
        float ground = 0;
    };
    int index(int x, int y) const { return y * width_ + x; }
    bool cellOf(Vec3 p, int& x, int& y) const;
    std::optional<int> nearestWalkable(Vec3 p) const;
    Vec3 cellCenter(int i) const;
    bool connected(int from, int to) const;

    NavSettings settings_;
    Vec3 origin_;
    int width_ = 0, height_ = 0;
    std::vector<Cell> cells_;
};

}  // namespace pb::game
