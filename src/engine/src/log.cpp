#include "pb/log.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <mutex>
#include <string>

#ifdef _WIN32
extern "C" __declspec(dllimport) void __stdcall OutputDebugStringA(const char*);
#endif

namespace pb::log {
namespace {

std::mutex g_mutex;
std::ofstream g_file;
std::atomic<Level> g_min{Level::Info};
std::atomic<unsigned> g_warnings{0};
std::atomic<unsigned> g_errors{0};

const char* levelName(Level l) {
    switch (l) {
        case Level::Trace: return "TRACE";
        case Level::Debug: return "DEBUG";
        case Level::Info:  return "INFO ";
        case Level::Warn:  return "WARN ";
        case Level::Error: return "ERROR";
    }
    return "?????";
}

}  // namespace

void init(const std::filesystem::path& file, Level minimum) {
    std::lock_guard lock(g_mutex);
    g_min = minimum;
    g_warnings = 0;
    g_errors = 0;
    if (g_file.is_open()) g_file.close();
    if (!file.empty()) {
        std::error_code ec;
        if (file.has_parent_path()) std::filesystem::create_directories(file.parent_path(), ec);
        g_file.open(file, std::ios::out | std::ios::trunc);
    }
}

void shutdown() {
    std::lock_guard lock(g_mutex);
    if (g_file.is_open()) g_file.close();
}

void setMinimumLevel(Level minimum) { g_min = minimum; }

unsigned warningCount() { return g_warnings; }
unsigned errorCount() { return g_errors; }

void write(Level level, std::string_view message) {
    if (level == Level::Warn) ++g_warnings;
    if (level == Level::Error) ++g_errors;
    if (level < g_min.load()) return;

    using namespace std::chrono;
    const auto now = floor<milliseconds>(system_clock::now());
    const auto tod = now - floor<days>(now);
    const hh_mm_ss hms{tod};
    std::string line = std::format("[{:02}:{:02}:{:02}.{:03}] [{}] {}\n",
                                   hms.hours().count(), hms.minutes().count(),
                                   hms.seconds().count(), hms.subseconds().count(),
                                   levelName(level), message);

    std::lock_guard lock(g_mutex);
    std::fputs(line.c_str(), stderr);
    if (g_file.is_open()) {
        g_file << line;
        g_file.flush();
    }
#ifdef _WIN32
    OutputDebugStringA(line.c_str());
#endif
}

}  // namespace pb::log
