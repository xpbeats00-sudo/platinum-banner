// Platinum Banner - where data, settings and saves live. Nothing is hardcoded:
// defaults derive from the executable's location and the user's local
// application-data folder, and every location can be overridden.
#pragma once

#include <filesystem>

namespace pb::app {

std::filesystem::path executableDirectory();
// <exe dir>/data unless overridden.
std::filesystem::path resolveDataDir(const std::filesystem::path& override);
// %LOCALAPPDATA%/PlatinumBanner unless overridden; falls back to <exe dir>/user.
std::filesystem::path resolveUserDir(const std::filesystem::path& override);

}  // namespace pb::app
