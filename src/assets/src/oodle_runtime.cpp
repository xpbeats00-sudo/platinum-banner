#include "pb/oodle_runtime.h"

#include <windows.h>

#include <cstdint>
#include <format>

#include "pb/log.h"

namespace pb::assets {
namespace {

// x64 has a single calling convention, so no annotation is needed.
using OodleLZDecompressFn = std::int64_t (*)(const void* src, std::int64_t srcLen, void* dst,
                                             std::int64_t dstLen, int fuzzSafe, int checkCrc,
                                             int verbosity, void* decBufBase, void* decBufSize,
                                             void* callback, void* callbackData,
                                             void* decoderMemory, void* decoderMemorySize,
                                             int threadPhase);

class OodleRuntime final : public BlockDecompressor {
public:
    OodleRuntime(HMODULE module, OodleLZDecompressFn fn, std::string label)
        : module_(module), fn_(fn), label_(std::move(label)) {}
    ~OodleRuntime() override {
        if (module_) FreeLibrary(module_);
    }
    OodleRuntime(const OodleRuntime&) = delete;
    OodleRuntime& operator=(const OodleRuntime&) = delete;

    bool decompress(std::span<const std::byte> stored, std::span<std::byte> out) override {
        if (stored.empty() || out.empty()) return false;
        // fuzz-safe on, no CRC check, quiet, all thread phases (3).
        const std::int64_t n = fn_(stored.data(), static_cast<std::int64_t>(stored.size()),
                                   out.data(), static_cast<std::int64_t>(out.size()), 1, 0, 0,
                                   nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, 3);
        return n == static_cast<std::int64_t>(out.size());
    }
    std::string name() const override { return label_; }

private:
    HMODULE module_;
    OodleLZDecompressFn fn_;
    std::string label_;
};

}  // namespace

std::unique_ptr<BlockDecompressor> loadOodleRuntime(const std::filesystem::path& dll,
                                                    std::string& error) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(dll, ec)) {
        error = std::format("runtime not found: {}", dll.string());
        return nullptr;
    }
    const std::filesystem::path full = std::filesystem::absolute(dll, ec);
    // Search only the DLL's own folder and System32 for its dependencies.
    HMODULE module = LoadLibraryExW(full.c_str(), nullptr,
                                    LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!module) {
        error = std::format("LoadLibraryEx failed for {} (error {})", full.string(), GetLastError());
        return nullptr;
    }
    auto fn = reinterpret_cast<OodleLZDecompressFn>(
        reinterpret_cast<void*>(GetProcAddress(module, "OodleLZ_Decompress")));
    if (!fn) {
        FreeLibrary(module);
        error = std::format("{} does not export OodleLZ_Decompress", full.filename().string());
        return nullptr;
    }
    const std::uintmax_t bytes = std::filesystem::file_size(full, ec);
    log::info("Oodle runtime loaded from user-supplied file {} ({} bytes)", full.filename().string(), bytes);
    return std::make_unique<OodleRuntime>(module, fn, full.filename().string());
}

}  // namespace pb::assets
