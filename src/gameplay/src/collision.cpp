#include "pb/collision.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace pb::game {
namespace {
constexpr float kSkin = 1e-4f;     // gap kept between a body and what it touches
constexpr float kOverlapEps = 1e-5f;
}  // namespace

bool Aabb::overlaps(const Aabb& o) const {
    return min.x < o.max.x && max.x > o.min.x && min.y < o.max.y && max.y > o.min.y &&
           min.z < o.max.z && max.z > o.min.z;
}

bool Aabb::contains(Vec3 p) const {
    return p.x >= min.x && p.x <= max.x && p.y >= min.y && p.y <= max.y && p.z >= min.z && p.z <= max.z;
}

std::optional<RayHit> raycastAabb(Vec3 origin, Vec3 dir, float maxDistance, const Aabb& box) {
    float tmin = 0.0f, tmax = maxDistance;
    int hitAxis = -1;
    float hitSign = 0.0f;
    for (int a = 0; a < 3; ++a) {
        const float o = axis(origin, a), d = axis(dir, a);
        const float lo = axis(box.min, a), hi = axis(box.max, a);
        if (std::fabs(d) < 1e-12f) {
            if (o < lo || o > hi) return std::nullopt;
            continue;
        }
        const float inv = 1.0f / d;
        float t0 = (lo - o) * inv, t1 = (hi - o) * inv;
        float sign = -1.0f;  // entering through the low face means normal points -axis
        if (t0 > t1) {
            std::swap(t0, t1);
            sign = 1.0f;
        }
        if (t0 > tmin) {
            tmin = t0;
            hitAxis = a;
            hitSign = sign;
        }
        tmax = std::min(tmax, t1);
        if (tmin > tmax) return std::nullopt;
    }
    RayHit h;
    h.distance = tmin;
    h.point = origin + dir * tmin;
    if (hitAxis >= 0) axis(h.normal, hitAxis) = hitSign;
    return h;
}

std::optional<RayHit> StaticWorld::raycast(Vec3 origin, Vec3 dir, float maxDistance) const {
    std::optional<RayHit> best;
    for (std::size_t i = 0; i < boxes_.size(); ++i) {
        const auto h = raycastAabb(origin, dir, best ? best->distance : maxDistance, boxes_[i]);
        if (h && (!best || h->distance < best->distance)) {
            best = h;
            best->index = static_cast<int>(i);
        }
    }
    return best;
}

bool StaticWorld::lineOfSight(Vec3 a, Vec3 b) const {
    const Vec3 d = b - a;
    const float len = length(d);
    if (len < 1e-6f) return true;
    const auto hit = raycast(a, d * (1.0f / len), len);
    return !hit || hit->distance >= len - 1e-3f;
}

bool StaticWorld::overlapsAny(const Aabb& body) const {
    return std::any_of(boxes_.begin(), boxes_.end(), [&](const Aabb& b) { return b.overlaps(body); });
}

float StaticWorld::sweepAxis(const Aabb& body, int a, float d) const {
    if (d == 0.0f) return 0.0f;
    const int b = (a + 1) % 3, c = (a + 2) % 3;
    for (const Aabb& box : boxes_) {
        // Only boxes overlapping in the two other axes can block this axis.
        if (!(axis(body.min, b) < axis(box.max, b) - kOverlapEps && axis(body.max, b) > axis(box.min, b) + kOverlapEps &&
              axis(body.min, c) < axis(box.max, c) - kOverlapEps && axis(body.max, c) > axis(box.min, c) + kOverlapEps)) {
            continue;
        }
        if (d > 0.0f) {
            const float gap = axis(box.min, a) - axis(body.max, a);
            if (gap >= -kSkin * 2 && gap < d) d = std::max(0.0f, gap - kSkin);
        } else {
            const float gap = axis(box.max, a) - axis(body.min, a);
            if (gap <= kSkin * 2 && gap > d) d = std::min(0.0f, gap + kSkin);
        }
    }
    return d;
}

MoveResult StaticWorld::moveAndSlide(const Aabb& body, Vec3 delta) const {
    MoveResult r;
    Aabb cur = body;
    constexpr int order[3] = {2, 0, 1};
    for (int a : order) {
        const float want = axis(delta, a);
        const float got = sweepAxis(cur, a, want);
        Vec3 step;
        axis(step, a) = got;
        cur = cur.translated(step);
        axis(r.moved, a) = got;
        if (std::fabs(got - want) > 1e-6f) {
            if (a == 2) (want < 0 ? r.hitFloor : r.hitCeiling) = true;
            else if (a == 0) r.hitWallX = true;
            else r.hitWallY = true;
        }
    }
    return r;
}

}  // namespace pb::game
