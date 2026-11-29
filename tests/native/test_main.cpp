#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "pb/log.h"
#include "pb/package.h"
#include "pb/package_catalog.h"
#include "pb_test.h"

namespace {

// Checks invariants on real, locally supplied package data. Returns 77
// (ctest SKIP_RETURN_CODE) when the data is not present.
int runGamedata(const char* dir) {
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) {
        std::printf("SKIP: game data directory not present: %s\n", dir);
        return 77;
    }
    const auto catalog = pb::assets::PackageCatalog::scan(dir);
    if (catalog.packages().empty()) {
        std::printf("SKIP: no .pkg files in %s\n", dir);
        return 77;
    }
    std::printf("%s", catalog.summary().c_str());

    int bad = 0;
    if (!catalog.rejected().empty()) {
        std::printf("FAIL: %zu files rejected by the header parser\n", catalog.rejected().size());
        ++bad;
    }
    if (catalog.inconsistentCount() != 0) {
        std::printf("FAIL: %zu packages whose header disagrees with the file name\n",
                    catalog.inconsistentCount());
        ++bad;
    }
    for (const auto& p : catalog.packages()) {
        // Every build string must embed its own numeric build id.
        if (p.header.buildString.find(std::to_string(p.header.buildId)) == std::string::npos) {
            std::printf("FAIL: build id %u not in build string of %s\n", p.header.buildId,
                        p.path.filename().string().c_str());
            ++bad;
            break;
        }
    }

    // Open every package: header, layout arithmetic and all table SHA-1s.
    // Every 16th package additionally has every entry read, which SHA-1
    // checks each stored block through the generation chain.
    std::size_t entries = 0, withData = 0, blocks = 0, compressed = 0, badTables = 0;
    std::size_t sampled = 0, readOk = 0, needOodle = 0, readOther = 0, riff = 0;
    std::uintmax_t readBytes = 0;
    std::vector<std::byte> data;
    for (std::size_t i = 0; i < catalog.packages().size(); ++i) {
        const auto& info = catalog.packages()[i];
        pb::assets::Package pkg;
        std::string err;
        if (!pkg.open(info.path, err) || !pkg.verification().ok()) {
            if (badTables++ < 5) {
                std::printf("FAIL: %s: %s\n", info.path.filename().string().c_str(),
                            err.empty() ? "table verification failed" : err.c_str());
            }
            continue;
        }
        entries += pkg.entries().size();
        blocks += pkg.blocks().size();
        for (const auto& b : pkg.blocks()) compressed += b.compressed() ? 1 : 0;
        for (const auto& e : pkg.entries()) withData += e.size != 0 ? 1 : 0;
        if (i % 16 != 0) continue;
        ++sampled;
        const auto resolver = catalog.resolverFor(pkg.header());
        for (std::uint32_t e = 0; e < pkg.entries().size(); ++e) {
            if (pkg.entries()[e].size == 0) continue;
            switch (pkg.readEntry(e, data, resolver)) {
                case pb::assets::ReadStatus::Ok:
                    ++readOk;
                    readBytes += data.size();
                    if (data.size() >= 12 && std::memcmp(data.data(), "RIFF", 4) == 0) ++riff;
                    break;
                case pb::assets::ReadStatus::CompressedBlock: ++needOodle; break;
                default:
                    if (readOther++ < 5) {
                        std::printf("FAIL: %s entry %u unreadable\n",
                                    info.path.filename().string().c_str(), e);
                    }
                    break;
            }
        }
    }
    std::printf("tables verified:      %zu/%zu packages\n",
                catalog.packages().size() - badTables, catalog.packages().size());
    std::printf("entries:              %zu (%zu with data)\n", entries, withData);
    std::printf("blocks:               %zu (%zu compressed, %.1f%%)\n", blocks, compressed,
                blocks ? 100.0 * static_cast<double>(compressed) / static_cast<double>(blocks) : 0.0);
    std::printf("entry read sample:    %zu packages: %zu read ok (%.1f MiB, %zu RIFF), "
                "%zu need Oodle, %zu other failures\n",
                sampled, readOk, static_cast<double>(readBytes) / (1024.0 * 1024.0), riff,
                needOodle, readOther);
    if (badTables != 0 || readOther != 0) ++bad;
    if (readOk == 0) {
        std::printf("FAIL: no entry could be read from the sample\n");
        ++bad;
    }

    std::printf(bad ? "gamedata checks FAILED\n" : "gamedata checks passed\n");
    return bad ? 1 : 0;
}

}  // namespace

int main(int argc, char** argv) {
    pb::log::init({}, pb::log::Level::Error);
    if (argc == 3 && std::strcmp(argv[1], "--gamedata") == 0) return runGamedata(argv[2]);

    int ran = 0;
    for (const auto& c : pbtest::registry()) {
        const int before = pbtest::failures();
        c.fn();
        ++ran;
        std::printf("[%s] %s\n", pbtest::failures() == before ? " ok " : "FAIL", c.name);
    }
    std::printf("%d tests, %d failed checks\n", ran, pbtest::failures());
    return pbtest::failures() == 0 ? 0 : 1;
}
