// Platinum Banner - small file helpers.
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace pb {

// Writes to "<file>.tmp" then replaces `file`, so a crash mid-write never
// leaves a half-written file behind. Creates parent directories.
bool writeFileAtomic(const std::filesystem::path& file, std::string_view contents);

std::optional<std::string> readFileText(const std::filesystem::path& file);

}  // namespace pb
