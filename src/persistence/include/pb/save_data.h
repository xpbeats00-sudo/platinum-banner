// Platinum Banner - local save data (original format).
//
// Text, one "key = value" per line, ending with "checksum = <sha1 hex>" over
// every byte before that line. Files are written atomically. A save whose
// checksum or version does not match is rejected rather than half-loaded.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace pb::persist {

inline constexpr int kSaveVersion = 1;

struct WeaponSave {
    std::string id;
    int magazine = 0;
    int reserve = 0;
};

struct SaveData {
    int version = kSaveVersion;
    std::string levelId;
    float position[3] = {0, 0, 0};
    float yaw = 0;
    float pitch = 0;
    float health = 100;
    std::vector<WeaponSave> weapons;
    int activeWeapon = 0;
    std::string missionId;
    std::string missionStatus;  // "active", "completed", ...
    int objectiveIndex = 0;
    int objectiveProgress = 0;
    std::vector<int> defeatedEnemies;  // indices into the level's enemy list
    std::vector<std::string> completedMissions;
    double playSeconds = 0;
    std::uint64_t saveCount = 0;
};

std::string serializeSave(const SaveData& s);
// Returns false with a reason on checksum, version or syntax errors.
bool parseSave(std::string_view text, SaveData& out, std::string& error);

bool writeSave(const std::filesystem::path& file, const SaveData& s, std::string& error);
bool readSave(const std::filesystem::path& file, SaveData& out, std::string& error);

}  // namespace pb::persist
