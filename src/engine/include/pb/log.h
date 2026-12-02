// Platinum Banner - logging.
#pragma once

#include <filesystem>
#include <format>
#include <string_view>
#include <utility>

namespace pb::log {

enum class Level { Trace, Debug, Info, Warn, Error };

// Opens (truncates) the log file. Safe to call again to redirect. An empty
// path logs to stderr / debugger only.
void init(const std::filesystem::path& file, Level minimum = Level::Info);
void shutdown();
void setMinimumLevel(Level minimum);

// Thread-safe. Writes "[HH:MM:SS.mmm] [LEVEL] message".
void write(Level level, std::string_view message);

// Number of messages written at Warn / Error since init (used by tests and
// by the smoke test to fail on unexpected errors).
unsigned warningCount();
unsigned errorCount();

template <class... Args>
void trace(std::format_string<Args...> f, Args&&... a) { write(Level::Trace, std::format(f, std::forward<Args>(a)...)); }
template <class... Args>
void debug(std::format_string<Args...> f, Args&&... a) { write(Level::Debug, std::format(f, std::forward<Args>(a)...)); }
template <class... Args>
void info(std::format_string<Args...> f, Args&&... a) { write(Level::Info, std::format(f, std::forward<Args>(a)...)); }
template <class... Args>
void warn(std::format_string<Args...> f, Args&&... a) { write(Level::Warn, std::format(f, std::forward<Args>(a)...)); }
template <class... Args>
void error(std::format_string<Args...> f, Args&&... a) { write(Level::Error, std::format(f, std::forward<Args>(a)...)); }

}  // namespace pb::log
