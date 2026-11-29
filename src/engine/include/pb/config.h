// Platinum Banner - INI-style configuration.
//
//   # comment            ; comment
//   [section]
//   key = value
//
// Keys are "section.key" internally. Unknown keys are preserved on save.
#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace pb {

class Config {
public:
    // Parses text; malformed lines are skipped and reported via warnings().
    static Config parse(std::string_view text);
    // Missing file -> empty config and false; never throws.
    static bool load(const std::filesystem::path& file, Config& out);
    // Writes atomically (temp file + replace). Returns false on I/O failure.
    bool save(const std::filesystem::path& file) const;

    std::string serialize() const;

    bool has(std::string_view key) const;
    std::optional<std::string> get(std::string_view key) const;
    std::string getString(std::string_view key, std::string_view fallback) const;
    int getInt(std::string_view key, int fallback) const;
    float getFloat(std::string_view key, float fallback) const;
    bool getBool(std::string_view key, bool fallback) const;

    void set(std::string_view key, std::string_view value);
    void setInt(std::string_view key, int value);
    void setFloat(std::string_view key, float value);
    void setBool(std::string_view key, bool value);

    const std::map<std::string, std::string, std::less<>>& values() const { return values_; }
    const std::vector<std::string>& warnings() const { return warnings_; }

private:
    std::map<std::string, std::string, std::less<>> values_;
    std::vector<std::string> warnings_;
};

}  // namespace pb
