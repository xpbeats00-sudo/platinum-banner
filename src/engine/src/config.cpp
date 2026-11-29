#include "pb/config.h"

#include <charconv>
#include <format>
#include <fstream>
#include <sstream>

#include "pb/file_util.h"

namespace pb {
namespace {

std::string_view trim(std::string_view s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) return {};
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

}  // namespace

Config Config::parse(std::string_view text) {
    Config c;
    std::string section;
    std::size_t lineNo = 0;
    while (!text.empty()) {
        const auto nl = text.find('\n');
        std::string_view line = trim(text.substr(0, nl));
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        ++lineNo;
        if (line.empty() || line.front() == '#' || line.front() == ';') continue;
        if (line.front() == '[') {
            if (line.back() != ']' || line.size() < 3) {
                c.warnings_.push_back(std::format("line {}: malformed section header", lineNo));
                continue;
            }
            section = std::string(trim(line.substr(1, line.size() - 2)));
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string_view::npos) {
            c.warnings_.push_back(std::format("line {}: expected key = value", lineNo));
            continue;
        }
        const std::string_view key = trim(line.substr(0, eq));
        if (key.empty()) {
            c.warnings_.push_back(std::format("line {}: empty key", lineNo));
            continue;
        }
        const std::string full = section.empty() ? std::string(key) : section + "." + std::string(key);
        c.values_[full] = std::string(trim(line.substr(eq + 1)));
    }
    return c;
}

bool Config::load(const std::filesystem::path& file, Config& out) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        out = Config{};
        return false;
    }
    std::stringstream ss;
    ss << in.rdbuf();
    out = parse(ss.str());
    return true;
}

std::string Config::serialize() const {
    // Group by section; keys without a section come first.
    std::map<std::string, std::vector<std::pair<std::string, std::string>>> bySection;
    for (const auto& [k, v] : values_) {
        const auto dot = k.find('.');
        if (dot == std::string::npos) bySection[""].emplace_back(k, v);
        else bySection[k.substr(0, dot)].emplace_back(k.substr(dot + 1), v);
    }
    std::string out = "# Platinum Banner configuration\n";
    for (const auto& [section, kvs] : bySection) {
        if (!section.empty()) out += std::format("\n[{}]\n", section);
        for (const auto& [k, v] : kvs) out += std::format("{} = {}\n", k, v);
    }
    return out;
}

bool Config::save(const std::filesystem::path& file) const {
    return writeFileAtomic(file, serialize());
}

bool Config::has(std::string_view key) const { return values_.find(key) != values_.end(); }

std::optional<std::string> Config::get(std::string_view key) const {
    const auto it = values_.find(key);
    if (it == values_.end()) return std::nullopt;
    return it->second;
}

std::string Config::getString(std::string_view key, std::string_view fallback) const {
    const auto v = get(key);
    return v ? *v : std::string(fallback);
}

int Config::getInt(std::string_view key, int fallback) const {
    const auto v = get(key);
    if (!v) return fallback;
    int out = 0;
    const auto r = std::from_chars(v->data(), v->data() + v->size(), out);
    return (r.ec == std::errc{} && r.ptr == v->data() + v->size()) ? out : fallback;
}

float Config::getFloat(std::string_view key, float fallback) const {
    const auto v = get(key);
    if (!v) return fallback;
    float out = 0;
    const auto r = std::from_chars(v->data(), v->data() + v->size(), out);
    return (r.ec == std::errc{} && r.ptr == v->data() + v->size()) ? out : fallback;
}

bool Config::getBool(std::string_view key, bool fallback) const {
    const auto v = get(key);
    if (!v) return fallback;
    if (*v == "1" || *v == "true" || *v == "yes" || *v == "on") return true;
    if (*v == "0" || *v == "false" || *v == "no" || *v == "off") return false;
    return fallback;
}

void Config::set(std::string_view key, std::string_view value) { values_[std::string(key)] = std::string(value); }
void Config::setInt(std::string_view key, int value) { set(key, std::to_string(value)); }
void Config::setFloat(std::string_view key, float value) { set(key, std::format("{}", value)); }
void Config::setBool(std::string_view key, bool value) { set(key, value ? "true" : "false"); }

}  // namespace pb
