#include "pb/save_data.h"

#include <charconv>
#include <format>
#include <map>

#include "pb/file_util.h"
#include "pb/sha1.h"

namespace pb::persist {
namespace {

constexpr std::string_view kChecksumKey = "checksum = ";

std::string_view trim(std::string_view s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == std::string_view::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

template <class T>
bool num(std::string_view s, T& out) {
    const auto r = std::from_chars(s.data(), s.data() + s.size(), out);
    return r.ec == std::errc{} && r.ptr == s.data() + s.size();
}

std::vector<std::string_view> splitComma(std::string_view s) {
    std::vector<std::string_view> out;
    while (true) {
        const auto c = s.find(',');
        out.push_back(trim(s.substr(0, c)));
        if (c == std::string_view::npos) break;
        s = s.substr(c + 1);
    }
    return out;
}

bool safeToken(std::string_view s) {
    // Identifiers are stored unquoted; refuse characters that would break the format.
    return s.find_first_of(",=\r\n") == std::string_view::npos;
}

std::string digest(std::string_view body) {
    return pb::toHex(pb::sha1(std::as_bytes(std::span(body.data(), body.size()))));
}

}  // namespace

std::string serializeSave(const SaveData& s) {
    std::string b = "# Platinum Banner save file - edits invalidate the checksum\n";
    b += std::format("version = {}\n", s.version);
    b += std::format("level = {}\n", s.levelId);
    b += std::format("position = {}, {}, {}\n", s.position[0], s.position[1], s.position[2]);
    b += std::format("yaw = {}\npitch = {}\nhealth = {}\n", s.yaw, s.pitch, s.health);
    b += std::format("active_weapon = {}\n", s.activeWeapon);
    for (std::size_t i = 0; i < s.weapons.size(); ++i) {
        b += std::format("weapon.{} = {}, {}, {}\n", i, s.weapons[i].id, s.weapons[i].magazine, s.weapons[i].reserve);
    }
    b += std::format("mission = {}\nmission_status = {}\n", s.missionId, s.missionStatus);
    b += std::format("objective = {}, {}\n", s.objectiveIndex, s.objectiveProgress);
    std::string defeated;
    for (int i : s.defeatedEnemies) defeated += (defeated.empty() ? "" : ", ") + std::to_string(i);
    b += std::format("defeated = {}\n", defeated);
    std::string done;
    for (const auto& m : s.completedMissions) done += (done.empty() ? "" : ", ") + m;
    b += std::format("completed_missions = {}\n", done);
    b += std::format("play_seconds = {}\nsave_count = {}\n", s.playSeconds, s.saveCount);
    b += std::string(kChecksumKey) + digest(b) + "\n";
    return b;
}

bool parseSave(std::string_view text, SaveData& out, std::string& error) {
    const auto pos = text.rfind(kChecksumKey);
    if (pos == std::string_view::npos || (pos != 0 && text[pos - 1] != '\n')) {
        error = "missing checksum";
        return false;
    }
    const std::string_view body = text.substr(0, pos);
    if (trim(text.substr(pos + kChecksumKey.size())) != digest(body)) {
        error = "checksum mismatch (file is corrupt or was edited)";
        return false;
    }

    std::map<std::string, std::string, std::less<>> kv;
    std::string_view rest = body;
    while (!rest.empty()) {
        const auto nl = rest.find('\n');
        const std::string_view line = trim(rest.substr(0, nl));
        rest = nl == std::string_view::npos ? std::string_view{} : rest.substr(nl + 1);
        if (line.empty() || line.front() == '#') continue;
        const auto eq = line.find('=');
        if (eq == std::string_view::npos) {
            error = std::format("malformed line '{}'", line);
            return false;
        }
        kv[std::string(trim(line.substr(0, eq)))] = std::string(trim(line.substr(eq + 1)));
    }

    SaveData s;
    const auto get = [&](std::string_view k) -> std::string_view {
        const auto it = kv.find(k);
        return it == kv.end() ? std::string_view{} : std::string_view(it->second);
    };
    if (!num(get("version"), s.version)) { error = "missing version"; return false; }
    if (s.version != kSaveVersion) {
        error = std::format("unsupported save version {} (expected {})", s.version, kSaveVersion);
        return false;
    }
    s.levelId = std::string(get("level"));
    const auto p = splitComma(get("position"));
    if (p.size() != 3 || !num(p[0], s.position[0]) || !num(p[1], s.position[1]) || !num(p[2], s.position[2])) {
        error = "bad position";
        return false;
    }
    if (!num(get("yaw"), s.yaw) || !num(get("pitch"), s.pitch) || !num(get("health"), s.health) ||
        !num(get("active_weapon"), s.activeWeapon)) {
        error = "bad player fields";
        return false;
    }
    for (int i = 0;; ++i) {
        const auto v = get(std::format("weapon.{}", i));
        if (v.empty()) break;
        const auto parts = splitComma(v);
        WeaponSave w;
        if (parts.size() != 3 || !num(parts[1], w.magazine) || !num(parts[2], w.reserve)) {
            error = std::format("bad weapon.{}", i);
            return false;
        }
        w.id = std::string(parts[0]);
        s.weapons.push_back(w);
    }
    s.missionId = std::string(get("mission"));
    s.missionStatus = std::string(get("mission_status"));
    const auto obj = splitComma(get("objective"));
    if (obj.size() != 2 || !num(obj[0], s.objectiveIndex) || !num(obj[1], s.objectiveProgress)) {
        error = "bad objective";
        return false;
    }
    if (const auto d = get("defeated"); !d.empty()) {
        for (const auto tok : splitComma(d)) {
            int idx = 0;
            if (!num(tok, idx) || idx < 0) { error = "bad defeated list"; return false; }
            s.defeatedEnemies.push_back(idx);
        }
    }
    if (const auto d = get("completed_missions"); !d.empty()) {
        for (const auto tok : splitComma(d)) s.completedMissions.emplace_back(tok);
    }
    if (!num(get("play_seconds"), s.playSeconds) || !num(get("save_count"), s.saveCount)) {
        error = "bad counters";
        return false;
    }
    out = std::move(s);
    return true;
}

bool writeSave(const std::filesystem::path& file, const SaveData& s, std::string& error) {
    for (const auto& w : s.weapons) {
        if (!safeToken(w.id)) { error = "weapon id contains reserved characters"; return false; }
    }
    for (const auto& m : s.completedMissions) {
        if (!safeToken(m)) { error = "mission id contains reserved characters"; return false; }
    }
    if (!safeToken(s.levelId) || !safeToken(s.missionId) || !safeToken(s.missionStatus)) {
        error = "identifier contains reserved characters";
        return false;
    }
    if (!pb::writeFileAtomic(file, serializeSave(s))) {
        error = std::format("cannot write {}", file.string());
        return false;
    }
    return true;
}

bool readSave(const std::filesystem::path& file, SaveData& out, std::string& error) {
    const auto text = pb::readFileText(file);
    if (!text) {
        error = std::format("cannot read {}", file.string());
        return false;
    }
    return parseSave(*text, out, error);
}

}  // namespace pb::persist
