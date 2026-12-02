#include "pb/navigation.h"

#include <algorithm>
#include <cmath>
#include <queue>

namespace pb::game {

void NavGrid::build(const StaticWorld& world, const Aabb& bounds, const NavSettings& s) {
    settings_ = s;
    origin_ = bounds.min;
    width_ = std::max(1, static_cast<int>(std::ceil((bounds.max.x - bounds.min.x) / s.cellSize)));
    height_ = std::max(1, static_cast<int>(std::ceil((bounds.max.y - bounds.min.y) / s.cellSize)));
    cells_.assign(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_), {});

    std::vector<float> surfaces;
    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            const float cx = origin_.x + (static_cast<float>(x) + 0.5f) * s.cellSize;
            const float cy = origin_.y + (static_cast<float>(y) + 0.5f) * s.cellSize;
            surfaces.clear();
            for (const Aabb& b : world.boxes()) {
                if (cx >= b.min.x && cx <= b.max.x && cy >= b.min.y && cy <= b.max.y) surfaces.push_back(b.max.z);
            }
            std::sort(surfaces.rbegin(), surfaces.rend());
            for (float z : surfaces) {
                // Geometry below jump height beside the cell does not block it:
                // that is a ledge the agent can hop onto, and the cell next to
                // it must stay walkable so the two levels connect.
                const float clearFrom = z + std::min(s.maxStepUp, s.agentHeight * 0.5f);
                const Aabb agent{{cx - s.agentRadius, cy - s.agentRadius, clearFrom},
                                 {cx + s.agentRadius, cy + s.agentRadius, z + s.agentHeight}};
                if (!world.overlapsAny(agent)) {
                    Cell& c = cells_[static_cast<std::size_t>(index(x, y))];
                    c.walkable = true;
                    c.ground = z;
                    break;
                }
            }
        }
    }
}

std::size_t NavGrid::walkableCells() const {
    return static_cast<std::size_t>(std::count_if(cells_.begin(), cells_.end(), [](const Cell& c) { return c.walkable; }));
}

bool NavGrid::cellOf(Vec3 p, int& x, int& y) const {
    x = static_cast<int>(std::floor((p.x - origin_.x) / settings_.cellSize));
    y = static_cast<int>(std::floor((p.y - origin_.y) / settings_.cellSize));
    return x >= 0 && y >= 0 && x < width_ && y < height_;
}

std::optional<float> NavGrid::groundAt(Vec3 p) const {
    int x, y;
    if (!cellOf(p, x, y)) return std::nullopt;
    const Cell& c = cells_[static_cast<std::size_t>(index(x, y))];
    return c.walkable ? std::optional<float>(c.ground) : std::nullopt;
}

Vec3 NavGrid::cellCenter(int i) const {
    const int x = i % width_, y = i / width_;
    return {origin_.x + (static_cast<float>(x) + 0.5f) * settings_.cellSize,
            origin_.y + (static_cast<float>(y) + 0.5f) * settings_.cellSize, cells_[static_cast<std::size_t>(i)].ground};
}

std::optional<int> NavGrid::nearestWalkable(Vec3 p) const {
    int x, y;
    cellOf(p, x, y);
    const int reach = static_cast<int>(std::ceil(1.5f / settings_.cellSize));
    std::optional<int> best;
    float bestD = 1e30f;
    for (int dy = -reach; dy <= reach; ++dy) {
        for (int dx = -reach; dx <= reach; ++dx) {
            const int nx = x + dx, ny = y + dy;
            if (nx < 0 || ny < 0 || nx >= width_ || ny >= height_) continue;
            const int i = index(nx, ny);
            const Cell& c = cells_[static_cast<std::size_t>(i)];
            if (!c.walkable) continue;
            // Prefer cells whose surface is near the point's height.
            const Vec3 cc = cellCenter(i);
            const float d = lengthXY(cc - p) + std::fabs(cc.z - p.z) * 0.5f;
            if (d < bestD) {
                bestD = d;
                best = i;
            }
        }
    }
    return best;
}

bool NavGrid::connected(int from, int to) const {
    const float dz = cells_[static_cast<std::size_t>(to)].ground - cells_[static_cast<std::size_t>(from)].ground;
    return dz <= settings_.maxStepUp && dz >= -settings_.maxDrop;
}

std::vector<Vec3> NavGrid::findPath(Vec3 start, Vec3 goal) const {
    std::vector<Vec3> path;
    if (!valid()) return path;
    const auto s = nearestWalkable(start);
    const auto g = nearestWalkable(goal);
    if (!s || !g) return path;
    if (*s == *g) {
        path.push_back(cellCenter(*g));
        return path;
    }

    const std::size_t n = cells_.size();
    std::vector<float> cost(n, 1e30f);
    std::vector<int> parent(n, -1);
    std::vector<bool> closed(n, false);
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<>> open;
    const Vec3 goalC = cellCenter(*g);
    const auto h = [&](int i) { return length(cellCenter(i) - goalC); };
    cost[static_cast<std::size_t>(*s)] = 0;
    open.push({h(*s), *s});

    constexpr int dxs[8] = {1, -1, 0, 0, 1, 1, -1, -1};
    constexpr int dys[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    while (!open.empty()) {
        const int cur = open.top().second;
        open.pop();
        if (closed[static_cast<std::size_t>(cur)]) continue;
        closed[static_cast<std::size_t>(cur)] = true;
        if (cur == *g) break;
        const int cx = cur % width_, cy = cur / width_;
        for (int k = 0; k < 8; ++k) {
            const int nx = cx + dxs[k], ny = cy + dys[k];
            if (nx < 0 || ny < 0 || nx >= width_ || ny >= height_) continue;
            const int ni = index(nx, ny);
            if (!cells_[static_cast<std::size_t>(ni)].walkable || closed[static_cast<std::size_t>(ni)]) continue;
            if (k >= 4) {
                // No corner cutting: both orthogonal neighbours must be walkable.
                if (!cells_[static_cast<std::size_t>(index(cx + dxs[k], cy))].walkable ||
                    !cells_[static_cast<std::size_t>(index(cx, cy + dys[k]))].walkable) {
                    continue;
                }
            }
            if (!connected(cur, ni)) continue;
            const float step = length(cellCenter(ni) - cellCenter(cur));
            const float c = cost[static_cast<std::size_t>(cur)] + step;
            if (c < cost[static_cast<std::size_t>(ni)]) {
                cost[static_cast<std::size_t>(ni)] = c;
                parent[static_cast<std::size_t>(ni)] = cur;
                open.push({c + h(ni), ni});
            }
        }
    }
    if (parent[static_cast<std::size_t>(*g)] < 0) return path;
    for (int i = *g; i != *s; i = parent[static_cast<std::size_t>(i)]) path.push_back(cellCenter(i));
    std::reverse(path.begin(), path.end());
    return path;
}

}  // namespace pb::game
