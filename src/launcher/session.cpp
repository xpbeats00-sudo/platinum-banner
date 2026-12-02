#include "pbl/session.h"

#include <algorithm>
#include <cctype>
#include <format>

namespace pbl {
namespace {

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
    return s;
}

template <class F>
void forEachLine(std::string_view text, F&& f) {
    std::size_t pos = 0;
    int line = 1;
    while (pos <= text.size()) {
        const std::size_t nl = text.find('\n', pos);
        const std::size_t end = nl == std::string_view::npos ? text.size() : nl;
        f(text.substr(pos, end - pos), line++);
        if (nl == std::string_view::npos) break;
        pos = nl + 1;
    }
}

// Splits "<first> <second> ..." on blanks; returns the first two tokens.
bool twoTokens(std::string_view line, std::string_view& a, std::string_view& b) {
    line = trim(line);
    const std::size_t sp = line.find_first_of(" \t");
    if (sp == std::string_view::npos) return false;
    a = line.substr(0, sp);
    std::string_view rest = trim(line.substr(sp));
    const std::size_t sp2 = rest.find_first_of(" \t");
    b = sp2 == std::string_view::npos ? rest : rest.substr(0, sp2);
    return !b.empty();
}

std::string lower(std::string_view s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

}  // namespace

std::vector<std::string> parseRedirectNames(std::string_view hostsList) {
    std::vector<std::string> names;
    forEachLine(hostsList, [&](std::string_view line, int) {
        std::string_view ip, name;
        if (!twoTokens(line, ip, name) || ip != "127.0.0.1") return;
        const std::string n = lower(name);
        if (std::find(names.begin(), names.end(), n) == names.end()) names.push_back(n);
    });
    return names;
}

std::vector<std::string> missingRedirects(std::string_view hostsFile, const std::vector<std::string>& names,
                                          std::string_view target) {
    std::vector<std::string> mapped;
    forEachLine(hostsFile, [&](std::string_view line, int) {
        const std::size_t hash = line.find('#');
        if (hash != std::string_view::npos) line = line.substr(0, hash);
        std::string_view ip, name;
        // Upstream writes exactly one name per line and checks for exactly that shape.
        if (!twoTokens(line, ip, name) || ip != target) return;
        if (trim(line).find_first_of(" \t", trim(line).find(name)) != std::string_view::npos) return;
        mapped.push_back(lower(name));
    });
    std::vector<std::string> missing;
    for (const std::string& n : names) {
        if (std::find(mapped.begin(), mapped.end(), lower(n)) == mapped.end()) missing.push_back(n);
    }
    return missing;
}

bool parseEnvProfile(std::string_view text, const std::map<std::string, std::string>& vars,
                     std::vector<std::pair<std::string, std::string>>& out, std::string& error) {
    bool ok = true;
    forEachLine(text, [&](std::string_view raw, int lineNo) {
        if (!ok) return;
        const std::string_view line = trim(raw);
        if (line.empty() || line.front() == '#') return;
        const std::size_t eq = line.find('=');
        if (eq == std::string_view::npos || eq == 0) {
            error = std::format("line {}: expected KEY=VALUE", lineNo);
            ok = false;
            return;
        }
        const std::string key(trim(line.substr(0, eq)));
        for (const char c : key) {
            if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_')) {
                error = std::format("line {}: bad variable name '{}'", lineNo, key);
                ok = false;
                return;
            }
        }
        std::string value;
        std::string_view v = trim(line.substr(eq + 1));
        while (!v.empty()) {
            const std::size_t open = v.find('{');
            if (open == std::string_view::npos) {
                value += v;
                break;
            }
            value += v.substr(0, open);
            const std::size_t close = v.find('}', open);
            if (close == std::string_view::npos) {
                error = std::format("line {}: unterminated '{{'", lineNo);
                ok = false;
                return;
            }
            const std::string name(v.substr(open + 1, close - open - 1));
            const auto it = vars.find(name);
            if (it == vars.end()) {
                error = std::format("line {}: unknown placeholder {{{}}}", lineNo, name);
                ok = false;
                return;
            }
            value += it->second;
            v = v.substr(close + 1);
        }
        out.emplace_back(key, std::move(value));
    });
    return ok;
}

std::string quoteArg(std::string_view arg) {
    if (!arg.empty() && arg.find_first_of(" \t\"") == std::string_view::npos) return std::string(arg);
    std::string out = "\"";
    std::size_t backslashes = 0;
    for (const char c : arg) {
        if (c == '\\') {
            ++backslashes;
            continue;
        }
        if (c == '"') {
            out.append(backslashes * 2 + 1, '\\');
        } else {
            out.append(backslashes, '\\');
        }
        backslashes = 0;
        out.push_back(c);
    }
    out.append(backslashes * 2, '\\');
    out.push_back('"');
    return out;
}

std::string lastLines(std::string_view text, std::size_t count) {
    std::vector<std::string> lines;
    std::size_t pos = 0;
    while (pos < text.size()) {
        std::size_t end = text.find('\n', pos);
        if (end == std::string_view::npos) end = text.size();
        std::string line;
        bool escape = false;
        for (char c : text.substr(pos, end - pos)) {
            if (escape) {  // inside ESC [ ... <letter>
                if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) escape = false;
            } else if (c == '\x1b') {
                escape = true;
            } else if (c != '\r') {
                line.push_back(c);
            }
        }
        if (!trim(line).empty()) lines.push_back(std::move(line));
        pos = end + 1;
    }
    std::string out;
    for (std::size_t i = lines.size() > count ? lines.size() - count : 0; i < lines.size(); ++i) {
        if (!out.empty()) out.push_back('\n');
        out += lines[i];
    }
    return out;
}

bool sameAddressSet(std::string_view a, std::string_view b) {
    const auto split = [](std::string_view s) {
        std::vector<std::string> parts;
        std::size_t pos = 0;
        while (pos <= s.size()) {
            const std::size_t comma = s.find(',', pos);
            const std::size_t end = comma == std::string_view::npos ? s.size() : comma;
            const std::string_view p = trim(s.substr(pos, end - pos));
            if (!p.empty()) parts.push_back(lower(p));
            if (comma == std::string_view::npos) break;
            pos = comma + 1;
        }
        std::sort(parts.begin(), parts.end());
        parts.erase(std::unique(parts.begin(), parts.end()), parts.end());
        return parts;
    };
    return split(a) == split(b);
}

}  // namespace pbl
