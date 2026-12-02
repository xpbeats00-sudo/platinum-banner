// Platinum Banner launcher - portable helpers (no OS calls), unit tested.
#pragma once

#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace pbl {

// Host names on the "127.0.0.1 <name>" lines of upstream's d1-hosts.txt, in order, de-duplicated.
std::vector<std::string> parseRedirectNames(std::string_view hostsList);

// Names that the hosts file does not map to exactly `target` (an "<ip> <name>" line; comments
// and other mappings are ignored).
std::vector<std::string> missingRedirects(std::string_view hostsFile, const std::vector<std::string>& names,
                                          std::string_view target);

// A session profile: KEY=VALUE lines, '#' comments, blank lines. `{NAME}` in a value is replaced
// from `vars`. Returns false with a message naming the line on a malformed line or an unknown
// placeholder. An empty value means "unset this variable".
bool parseEnvProfile(std::string_view text, const std::map<std::string, std::string>& vars,
                     std::vector<std::pair<std::string, std::string>>& out, std::string& error);

// One argument quoted for a Windows command line (CommandLineToArgvW rules).
std::string quoteArg(std::string_view arg);

// The last `count` non-blank lines of a log, for an error dialog: line ends normalised to '\n'
// and terminal colour sequences (ESC [ ... letter) removed.
std::string lastLines(std::string_view text, std::size_t count);

// True if two comma-separated address lists name the same set (order, case and spaces ignored).
bool sameAddressSet(std::string_view a, std::string_view b);

}  // namespace pbl
