#include <cstdio>
#include <cstring>
#include <algorithm>
#include <filesystem>
#include <map>
#include <utility>
#include <string>
#include <vector>

#include <memory>

#include "pb/log.h"
#include "pb/oodle_runtime.h"
#include "pb/package.h"
#include "pb/package_catalog.h"
#include "pb_test.h"

namespace {

// Checks invariants on real, locally supplied package data. Returns 77
// (ctest SKIP_RETURN_CODE) when the data is not present.
int runGamedata(const char* dir, const char* oodleDll) {
    std::error_code ec;
    std::unique_ptr<pb::assets::BlockDecompressor> decompressor;
    if (oodleDll) {
        std::string err;
        decompressor = pb::assets::loadOodleRuntime(oodleDll, err);
        if (!decompressor) {
            std::printf("FAIL: cannot load decompression runtime: %s\n", err.c_str());
            return 1;
        }
        std::printf("decompression runtime: %s\n", decompressor->name().c_str());
    }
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
    std::size_t sampled = 0, readOk = 0, needOodle = 0, readOther = 0, riff = 0, decodedEntries = 0;
    std::size_t decompressFailed = 0;
    std::uintmax_t readBytes = 0;
    std::size_t namedTags = 0, namedTagsOwnPackage = 0, namedTagsOddNames = 0;
    std::vector<std::byte> data;
    // (type, subtype) -> all entries with data, estate-wide (tables only).
    std::map<std::pair<int, int>, std::size_t> classCensus;
    // (type, subtype) -> first-4-bytes magic -> count, over readable sampled entries.
    std::map<std::pair<int, int>, std::map<std::string, std::size_t>> magicByClass;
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
        for (const auto& t : pkg.namedTags()) {
            ++namedTags;
            if (pb::assets::tagPackageId(t.tag) == pkg.header().packageId) ++namedTagsOwnPackage;
            if (t.name.empty() || t.name.find('?') != std::string::npos) ++namedTagsOddNames;
        }
        for (const auto& e : pkg.entries()) {
            if (e.size == 0) continue;
            ++withData;
            ++classCensus[{e.type(), e.subtype()}];
        }
        if (i % 16 != 0) continue;
        ++sampled;
        const auto resolver = catalog.resolverFor(pkg.header());
        for (std::uint32_t e = 0; e < pkg.entries().size(); ++e) {
            if (pkg.entries()[e].size == 0) continue;
            switch (pkg.readEntry(e, data, resolver, decompressor.get())) {
                case pb::assets::ReadStatus::Ok: {
                    ++readOk;
                    if (pkg.entryStartsCompressed(e)) ++decodedEntries;
                    readBytes += data.size();
                    if (data.size() >= 12 && std::memcmp(data.data(), "RIFF", 4) == 0) ++riff;
                    std::string magic = "(short)";
                    if (data.size() >= 4) {
                        magic.clear();
                        for (std::size_t k = 0; k < 4; ++k) {
                            const auto c = static_cast<unsigned char>(data[k]);
                            if (c >= 0x20 && c < 0x7F) {
                                magic.push_back(static_cast<char>(c));
                            } else {
                                char hex[8];
                                std::snprintf(hex, sizeof(hex), "<%02x>", static_cast<unsigned>(c));
                                magic += hex;
                            }
                        }
                    }
                    const auto& en = pkg.entries()[e];
                    ++magicByClass[{en.type(), en.subtype()}][magic];
                    break;
                }
                case pb::assets::ReadStatus::CompressedBlock: ++needOodle; break;
                case pb::assets::ReadStatus::DecompressFailed:
                    if (decompressFailed++ < 5) {
                        std::printf("FAIL: %s entry %u: decompression failed\n",
                                    info.path.filename().string().c_str(), e);
                    }
                    break;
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
    if (decompressor) {
        std::printf("decompressed entries: %zu read through compressed blocks, %zu decompression failures\n",
                    decodedEntries, decompressFailed);
        if (decompressFailed != 0 || decodedEntries == 0) ++bad;
    }
    std::printf("named tags:           %zu (%zu name an entry of their own package, %zu with "
                "empty or non-printable names)\n",
                namedTags, namedTagsOwnPackage, namedTagsOddNames);
    // Upstream measured 99.7% own-package tags on its corpus; require a clear majority
    // and fully printable names, which is what makes the record layout credible.
    if (namedTags == 0 || namedTagsOwnPackage * 10 < namedTags * 9 || namedTagsOddNames != 0) {
        std::printf("FAIL: named-tag table does not decode as documented\n");
        ++bad;
    }
    std::printf("entry classes (type:subtype) across all packages, by count:\n");
    std::vector<std::pair<std::size_t, std::pair<int, int>>> ranked;
    for (const auto& [cls, n] : classCensus) ranked.emplace_back(n, cls);
    std::sort(ranked.rbegin(), ranked.rend());
    for (const auto& [n, cls] : ranked) {
        const auto info = pb::assets::describeResourceClass(static_cast<std::uint8_t>(cls.first),
                                                            static_cast<std::uint8_t>(cls.second));
        std::printf("  %3d:%-3d %9zu  %-46s", cls.first, cls.second, n,
                    info.label ? info.label : "(no label)");
        const auto it = magicByClass.find(cls);
        if (it != magicByClass.end()) {
            std::vector<std::pair<std::size_t, std::string>> mags;
            for (const auto& [m, c] : it->second) mags.emplace_back(c, m);
            std::sort(mags.rbegin(), mags.rend());
            std::printf(" readable sample:");
            for (std::size_t k = 0; k < mags.size() && k < 3; ++k) {
                std::printf(" [%s] x%zu", mags[k].second.c_str(), mags[k].first);
            }
            if (mags.size() > 3) std::printf(" (+%zu other magics)", mags.size() - 3);
        }
        std::printf("\n");
    }
    // Claim under test: every readable Wwise stream entry (8:21) is a RIFF file.
    if (const auto it = magicByClass.find({8, 21}); it != magicByClass.end()) {
        std::size_t total = 0, riffCount = 0;
        for (const auto& [m, c] : it->second) {
            if (m == "(short)") continue;  // under 4 bytes: carries no magic
            total += c;
            if (m == "RIFF") riffCount += c;
        }
        std::printf("class 8:21 RIFF check: %zu/%zu\n", riffCount, total);
        if (riffCount != total) ++bad;
    }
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
    std::setvbuf(stdout, nullptr, _IONBF, 0);  // keep output if a test crashes
    pb::log::init({}, pb::log::Level::Error);
    // --gamedata DIR [OODLE_DLL]: real-data checks; the DLL is user-supplied.
    if ((argc == 3 || argc == 4) && std::strcmp(argv[1], "--gamedata") == 0) {
        return runGamedata(argv[2], argc == 4 ? argv[3] : nullptr);
    }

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
