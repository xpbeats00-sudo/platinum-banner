// Platinum Banner - axis-aligned collision for static level geometry.
//
// Bodies are axis-aligned boxes; level geometry is a set of static boxes.
// Movement uses per-axis sweeps (move-and-slide), which is exact for boxes and
// keeps characters from tunnelling at any frame rate.
#pragma once

#include <optional>
#include <vector>

#include "pb/math.h"

namespace pb::game {

struct Aabb {
    Vec3 min;
    Vec3 max;

    static Aabb fromCenter(Vec3 center, Vec3 halfExtents) {
        return {center - halfExtents, center + halfExtents};
    }
    Vec3 center() const { return (min + max) * 0.5f; }
    Vec3 halfExtents() const { return (max - min) * 0.5f; }
    Aabb translated(Vec3 d) const { return {min + d, max + d}; }
    bool overlaps(const Aabb& o) const;
    bool contains(Vec3 p) const;
};

struct RayHit {
    float distance = 0;
    Vec3 point;
    Vec3 normal;
    int index = -1;  // which box (StaticWorld) or which target (caller-defined)
};

// Ray against one box. `dir` must be normalised. Rays starting inside the box
// report distance 0.
std::optional<RayHit> raycastAabb(Vec3 origin, Vec3 dir, float maxDistance, const Aabb& box);

struct MoveResult {
    Vec3 moved;              // displacement actually applied
    bool hitFloor = false;   // blocked while moving down
    bool hitCeiling = false; // blocked while moving up
    bool hitWallX = false;
    bool hitWallY = false;
};

class StaticWorld {
public:
    void add(const Aabb& box) { boxes_.push_back(box); }
    void clear() { boxes_.clear(); }
    const std::vector<Aabb>& boxes() const { return boxes_; }

    std::optional<RayHit> raycast(Vec3 origin, Vec3 dir, float maxDistance) const;
    // True when nothing static lies strictly between a and b.
    bool lineOfSight(Vec3 a, Vec3 b) const;
    bool overlapsAny(const Aabb& body) const;
    // Moves `body` by `delta`, sliding along anything it touches. Axis order:
    // Z (vertical) first so floors resolve before walls, then X, then Y.
    MoveResult moveAndSlide(const Aabb& body, Vec3 delta) const;

private:
    float sweepAxis(const Aabb& body, int axisIndex, float delta) const;
    std::vector<Aabb> boxes_;
};

}  // namespace pb::game
