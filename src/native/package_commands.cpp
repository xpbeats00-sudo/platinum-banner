// Platinum Banner - package inspection commands (read-only).
#include "package_commands.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "pb/asset_reports.h"
#include "pb/oodle_runtime.h"
#include "pb/package.h"
#include "pb/package_catalog.h"

namespace pb::app {

namespace {

std::unique_ptr<pb::assets::BlockDecompressor> loadDecompressor(const Options& opt, bool& failed) {
    failed = false;
    if (opt.oodleDll.empty()) return nullptr;
    std::string err;
    auto dec = pb::assets::loadOodleRuntime(opt.oodleDll, err);
    if (!dec) {
        std::cerr << "cannot use --oodle: " << err << "\n";
        failed = true;
    }
    return dec;
}

}  // namespace

int runPackageSummary(const Options& opt) {
    namespace as = pb::assets;
    const as::PackageCatalog catalog = as::PackageCatalog::scan(opt.packagesDir);
    std::cout << catalog.summary();
    if (catalog.packages().empty()) return 2;
    bool decFailed = false;
    auto decompressor = loadDecompressor(opt, decFailed);
    if (decFailed) return 2;

    if (!opt.catalogOut.empty()) {
        std::ofstream csv(opt.catalogOut, std::ios::trunc);
        if (!csv) {
            std::cerr << "cannot write " << opt.catalogOut.string() << "\n";
            return 3;
        }
        const auto s = as::exportEntryCatalog(catalog, csv);
        std::cout << std::format("catalog: {} packages (newest patch layer of each chain), {} entries, "
                                 "{} with data, {} starting in a compressed block, {} packages failed -> {}\n",
                                 s.packages, s.entries, s.entriesWithData, s.entriesStartCompressed,
                                 s.packagesFailed, opt.catalogOut.string());
        if (s.packagesFailed) return 1;
    }
    if (!opt.audioReport.empty()) {
        std::ofstream csv(opt.audioReport, std::ios::trunc);
        if (!csv) {
            std::cerr << "cannot write " << opt.audioReport.string() << "\n";
            return 3;
        }
        const auto s = as::exportAudioReport(catalog, csv, static_cast<std::size_t>(opt.maxPackages),
                                             decompressor.get());
        std::cout << as::summarize(s) << "audio report -> " << opt.audioReport.string() << "\n";
        if (s.otherFailures) return 1;
    }
    return 0;
}

int runPackageInfo(const Options& opt) {
    namespace as = pb::assets;
    as::Package pkg;
    std::string err;
    if (!pkg.open(opt.packageInfo, err)) {
        std::cerr << "cannot open package: " << err << "\n";
        return 2;
    }
    const as::PackageHeader& h = pkg.header();
    const as::TableVerification& v = pkg.verification();
    std::size_t withData = 0, compressedBlocks = 0, startCompressed = 0;
    std::uint64_t logicalBytes = 0;
    std::map<std::uint32_t, std::size_t> classes;
    std::map<std::uint16_t, std::size_t> generations;
    for (std::uint32_t i = 0; i < pkg.entries().size(); ++i) {
        const as::PackageEntry& e = pkg.entries()[i];
        if (e.size == 0) continue;
        ++withData;
        logicalBytes += e.size;
        ++classes[e.classTag];
        if (pkg.entryStartsCompressed(i)) ++startCompressed;
    }
    for (const as::PackageBlock& b : pkg.blocks()) {
        compressedBlocks += b.compressed() ? 1 : 0;
        ++generations[b.generation];
    }
    const auto yn = [](bool b) { return b ? "ok" : "MISMATCH"; };
    std::cout << std::format("file:             {}\n", opt.packageInfo.filename().string())
              << std::format("package id:       0x{:04x}  generation {}  language {}\n", h.packageId, h.patchId, h.languageId)
              << std::format("content build:    {} rev {}  \"{}\"\n", h.buildId, h.contentRevision, h.buildString)
              << std::format("size field:       {}   layout: {}\n", yn(v.sizeFieldMatches), yn(v.layoutMatches))
              << std::format("table SHA-1:      entries {}  blocks {}  symbols {}\n", yn(v.entryTableHash), yn(v.blockTableHash), yn(v.symbolTableHash))
              << std::format("entries:          {} ({} with data, {} logical bytes)\n", pkg.entries().size(), withData, logicalBytes)
              << std::format("  first block compressed: {}   uncompressed: {}\n", startCompressed, withData - startCompressed)
              << std::format("blocks:           {} ({} Oodle-compressed)\n", pkg.blocks().size(), compressedBlocks)
              << std::format("symbols:          {}\n", h.symbols.count);
    std::cout << "blocks by owning generation:";
    for (const auto& [gen, n] : generations) std::cout << std::format("  gen{}={}", gen, n);
    std::cout << "\n";
    if (!pkg.namedTags().empty()) {
        std::cout << "named tags:\n";
        for (const as::NamedTag& t : pkg.namedTags()) {
            std::cout << std::format("  0x{:08x}  class 0x{:08x}  {}\n", t.tag, t.classTag, t.name);
        }
    }
    std::map<std::pair<int, int>, std::size_t> byClass;
    for (const as::PackageEntry& e : pkg.entries()) {
        if (e.size != 0) ++byClass[{e.type(), e.subtype()}];
    }
    std::cout << "entry classes (type:subtype):\n";
    for (const auto& [cls, n] : byClass) {
        const auto info = as::describeResourceClass(static_cast<std::uint8_t>(cls.first),
                                                    static_cast<std::uint8_t>(cls.second));
        std::cout << std::format("  {:>3}:{:<3} x{:<6} {}\n", cls.first, cls.second, n,
                                 info.label ? info.label : "(no label)");
    }
    std::vector<std::pair<std::size_t, std::uint32_t>> top;
    for (const auto& [tag, n] : classes) top.emplace_back(n, tag);
    std::sort(top.rbegin(), top.rend());
    std::cout << "most common class tags (meaning not decoded):\n";
    for (std::size_t i = 0; i < top.size() && i < 8; ++i) {
        std::cout << std::format("  0x{:08x}  x{}\n", top[i].second, top[i].first);
    }

    if (opt.extractEntry < 0) return v.ok() ? 0 : 1;
    if (opt.extractOut.empty()) {
        std::cerr << "--extract-entry requires --out FILE\n";
        return 64;
    }
    as::PackageCatalog catalog;
    as::Package::GenerationResolver resolver;
    if (!opt.packagesDir.empty()) {
        catalog = as::PackageCatalog::scan(opt.packagesDir);
        resolver = catalog.resolverFor(h);
    }
    bool decFailed = false;
    auto decompressor = loadDecompressor(opt, decFailed);
    if (decFailed) return 2;
    std::vector<std::byte> data;
    const as::ReadStatus st = pkg.readEntry(static_cast<std::uint32_t>(opt.extractEntry), data, resolver,
                                            decompressor.get());
    if (st != as::ReadStatus::Ok) {
        std::cerr << "cannot read entry " << opt.extractEntry << ": " << as::toString(st) << "\n";
        return 3;
    }
    std::ofstream out(opt.extractOut, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    if (!out) {
        std::cerr << "cannot write " << opt.extractOut.string() << "\n";
        return 3;
    }
    std::cout << std::format("entry {} -> {} ({} bytes, block hashes verified)\n", opt.extractEntry,
                             opt.extractOut.string(), data.size());
    return 0;
}

}  // namespace pb::app
