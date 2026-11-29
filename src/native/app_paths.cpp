#include "app_paths.h"

#include <windows.h>

#include <string>

namespace pb::app {

std::filesystem::path executableDirectory() {
    std::wstring buf(MAX_PATH, L'\0');
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
        if (n == 0) return std::filesystem::current_path();
        if (n < buf.size()) {
            buf.resize(n);
            break;
        }
        buf.resize(buf.size() * 2);
    }
    return std::filesystem::path(buf).parent_path();
}

std::filesystem::path resolveDataDir(const std::filesystem::path& override) {
    if (!override.empty()) return override;
    return executableDirectory() / "data";
}

std::filesystem::path resolveUserDir(const std::filesystem::path& override) {
    if (!override.empty()) return override;
    std::wstring buf(32768, L'\0');
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf.data(), static_cast<DWORD>(buf.size()));
    if (n > 0 && n < buf.size()) {
        buf.resize(n);
        return std::filesystem::path(buf) / "PlatinumBanner";
    }
    return executableDirectory() / "user";
}

}  // namespace pb::app
