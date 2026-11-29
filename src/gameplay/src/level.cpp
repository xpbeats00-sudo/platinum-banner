#include "pb/level.h"

#include <charconv>
#include <format>
#include <vector>

namespace pb::game {
namespace {

std::vector<std::string_view> split(std::string_view line) {
    std::vector<std::string_view> out;
    std::size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
        const std::size_t start = i;
        while (i < line.size() && line[i] != ' ' && line[i] != '\t') ++i;
        if (i > start) out.push_back(line.substr(start, i - start));
    }
    return out;
}

bool toFloat(std::string_view s, float& out) {
    const auto r = std::from_chars(s.data(), s.data() + s.size(), out);
    return r.ec == std::errc{} && r.ptr == s.data() + s.size();
}

bool toInt(std::string_view s, int& out) {
    const auto r = std::from_chars(s.data(), s.data() + s.size(), out);
    return r.ec == std::errc{} && r.ptr == s.data() + s.size();
}

std::string joinFrom(const std::vector<std::string_view>& t, std::size_t from) {
    std::string s;
    for (std::size_t i = from; i < t.size(); ++i) {
        if (!s.empty()) s += ' ';
        s += t[i];
    }
    return s;
}

bool floats(const std::vector<std::string_view>& t, std::size_t from, std::size_t n, float* out) {
    if (t.size() < from + n) return false;
    for (std::size_t i = 0; i < n; ++i) {
        if (!toFloat(t[from + i], out[i])) return false;
    }
    return true;
}

Aabb boxFrom(const float* v) {
    return Aabb::fromCenter({v[0], v[1], v[2]}, {v[3] * 0.5f, v[4] * 0.5f, v[5] * 0.5f});
}

}  // namespace

bool parseLevel(std::string_view text, LevelDef& out, std::string& error) {
    out = LevelDef{};
    std::size_t lineNo = 0;
    while (!text.empty()) {
        const auto nl = text.find('\n');
        std::string_view line = text.substr(0, nl);
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        ++lineNo;
        if (const auto hash = line.find('#'); hash != std::string_view::npos) line = line.substr(0, hash);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        const auto t = split(line);
        if (t.empty()) continue;
        const auto fail = [&](std::string_view what) {
            error = std::format("line {}: {}", lineNo, what);
            return false;
        };
        const std::string_view cmd = t[0];
        float v[9];
        if (cmd == "name") {
            out.name = joinFrom(t, 1);
        } else if (cmd == "spawn") {
            if (!floats(t, 1, 4, v)) return fail("spawn needs x y z yaw");
            out.spawn = {v[0], v[1], v[2]};
            out.spawnYaw = radians(v[3]);
        } else if (cmd == "box") {
            if (!floats(t, 1, 9, v)) return fail("box needs cx cy cz sx sy sz r g b");
            if (v[3] <= 0 || v[4] <= 0 || v[5] <= 0) return fail("box size must be positive");
            LevelBox b;
            b.box = boxFrom(v);
            b.color = {v[6], v[7], v[8]};
            if (t.size() > 10) {
                if (t[10] == "plain") b.material = Material::Plain;
                else if (t[10] == "checker") b.material = Material::Checker;
                else if (t[10] == "grid") b.material = Material::Grid;
                else return fail("unknown material");
            }
            out.boxes.push_back(b);
        } else if (cmd == "enemy") {
            if (t.size() < 5 || !floats(t, 2, 3, v)) return fail("enemy needs def_id x y z");
            out.enemies.push_back({std::string(t[1]), {v[0], v[1], v[2]}});
        } else if (cmd == "weapon") {
            if (t.size() != 2) return fail("weapon needs def_id");
            out.weapons.emplace_back(t[1]);
        } else if (cmd == "mission") {
            if (t.size() < 2) return fail("mission needs id");
            out.mission.id = std::string(t[1]);
            out.mission.name = joinFrom(t, 2);
        } else if (cmd == "reach") {
            if (!floats(t, 1, 6, v) || t.size() < 8) return fail("reach needs cx cy cz sx sy sz text");
            ObjectiveDef o;
            o.type = ObjectiveType::ReachArea;
            o.area = boxFrom(v);
            o.text = joinFrom(t, 7);
            out.mission.objectives.push_back(o);
        } else if (cmd == "defeat") {
            int count = 0;
            if (t.size() < 4 || !toInt(t[1], count) || count <= 0) return fail("defeat needs count tag text");
            ObjectiveDef o;
            o.type = ObjectiveType::DefeatEnemies;
            o.count = count;
            o.targetTag = std::string(t[2]);
            o.text = joinFrom(t, 3);
            out.mission.objectives.push_back(o);
        } else if (cmd == "interact") {
            if (t.size() < 9 || !floats(t, 2, 6, v)) return fail("interact needs id cx cy cz sx sy sz text");
            ObjectiveDef o;
            o.type = ObjectiveType::Interact;
            o.targetTag = std::string(t[1]);
            o.area = boxFrom(v);
            o.text = joinFrom(t, 8);
            out.mission.objectives.push_back(o);
        } else {
            return fail(std::format("unknown statement '{}'", cmd));
        }
    }
    if (out.boxes.empty()) {
        error = "level has no geometry";
        return false;
    }
    return true;
}

}  // namespace pb::game
