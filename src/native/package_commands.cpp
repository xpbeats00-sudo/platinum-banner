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
#include "pb/string_table.h"
#include "pb/texture.h"
#include "pb/texture_resolver.h"
#include "pb/image.h"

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

// Searches decoded entries for a text, as UTF-8 and as UTF-16LE. Research aid: prints where a
// string lives and the bytes around it; it writes nothing.
int runFindText(const Options& opt, const pb::assets::PackageCatalog& catalog,
                pb::assets::BlockDecompressor* decompressor) {
    namespace as = pb::assets;
    std::vector<std::byte> utf8, utf16;
    for (const char c : opt.findText) {
        utf8.push_back(static_cast<std::byte>(c));
        utf16.push_back(static_cast<std::byte>(c));
        utf16.push_back(std::byte{0});
    }
    std::size_t packages = 0, entries = 0, unreadable = 0, hits = 0;
    std::vector<std::byte> data;
    for (const as::PackageInfo* info : as::newestGenerations(catalog)) {
        const std::string file = info->path.filename().string();
        if (!opt.nameFilter.empty() && file.find(opt.nameFilter) == std::string::npos) continue;
        as::Package pkg;
        std::string err;
        if (!pkg.open(info->path, err)) continue;
        ++packages;
        const auto resolver = catalog.resolverFor(pkg.header());
        for (std::uint32_t e = 0; e < pkg.entries().size(); ++e) {
            const as::PackageEntry& entry = pkg.entries()[e];
            if (entry.size == 0 || entry.type() == 8) continue;  // skip audio and movie streams
            if (pkg.readEntry(e, data, resolver, decompressor) != as::ReadStatus::Ok) {
                ++unreadable;
                continue;
            }
            ++entries;
            for (const auto* needle : {&utf8, &utf16}) {
                auto it = data.begin();
                while ((it = std::search(it, data.end(), needle->begin(), needle->end())) != data.end()) {
                    const std::size_t off = static_cast<std::size_t>(it - data.begin());
                    if (++hits <= 60) {
                        const std::size_t from = off >= 48 ? off - 48 : 0;
                        const std::size_t to = std::min(data.size(), off + needle->size() + 64);
                        std::string hex, text;
                        for (std::size_t k = from; k < to; ++k) {
                            const auto b = static_cast<unsigned char>(data[k]);
                            hex += std::format("{:02x} ", b);
                            text.push_back(b >= 0x20 && b < 0x7F ? static_cast<char>(b) : '.');
                        }
                        std::cout << std::format("{} entry {} ({}:{}, {} bytes) offset 0x{:x} {}\n  {}\n  {}\n", file, e,
                                                 entry.type(), entry.subtype(), data.size(), off,
                                                 needle == &utf8 ? "utf-8" : "utf-16le", hex, text);
                    }
                    ++it;
                }
            }
        }
    }
    std::cout << std::format("find-text: {} packages, {} entries searched, {} unreadable, {} matches{}\n", packages,
                             entries, unreadable, hits, hits > 60 ? " (first 60 shown)" : "");
    return 0;
}

// Texture census and export. Research aid: reads only, writes BMPs to --out.
int runTextures(const Options& opt, const pb::assets::PackageCatalog& catalog,
                pb::assets::BlockDecompressor* decompressor) {
    namespace as = pb::assets;
    as::TextureResolver textures(catalog, decompressor);
    std::map<std::string, std::size_t> census;  // keyed counters
    std::map<std::uint8_t, std::size_t> formats;
    std::size_t headers = 0, resolved = 0, exported = 0, decodeFail = 0;
    const std::size_t wanted = static_cast<std::size_t>(std::max<long long>(0, opt.exportTextures));
    if (wanted > 0 && !opt.extractOut.empty()) std::filesystem::create_directories(opt.extractOut);
    for (const as::PackageInfo* info : as::newestGenerations(catalog)) {
        const std::string file = info->path.filename().string();
        if (!opt.nameFilter.empty() && file.find(opt.nameFilter) == std::string::npos) continue;
        as::Package pkg;
        std::string err;
        if (!pkg.open(info->path, err)) continue;
        for (std::uint32_t e = 0; e < pkg.entries().size(); ++e) {
            const as::PackageEntry& en = pkg.entries()[e];
            if (en.size == 0 || en.type() != 32 || en.subtype() != 1) continue;
            ++headers;
            std::string why;
            const auto r = textures.resolve(pkg, e, &why);
            if (!r) {
                ++census[why];
                continue;
            }
            ++resolved;
            ++census[r->chain];
            ++formats[r->header.format];
            const auto& h = r->header;
            if (exported >= wanted || opt.extractOut.empty()) continue;
            const auto linear = as::untilePs4(r->data, h.width, h.height, h.format);
            const auto rgba = linear.empty() ? std::vector<std::uint8_t>{} : as::decodeToRgba(linear, h.width, h.height, h.format);
            std::cout << std::format("{} entry {}: {}x{} {} (word 0x{:04x}) data {} bytes, depth {} array {} flags {:08x} {:08x} {:08x} [{}]{}\n",
                                     file, e, h.width, h.height, as::gcnFormatName(h.format), h.formatWord, r->data.size(),
                                     h.depth, h.arraySize, h.flags1, h.flags2, h.flags3, r->chain,
                                     rgba.empty() ? "  not decoded" : "");
            if (rgba.empty()) {
                ++decodeFail;
                continue;
            }
            const auto out = opt.extractOut / std::format("{:03}_{}_e{}_{}x{}_{}.bmp", exported, file.substr(0, file.size() - 4), e,
                                                          h.width, h.height, as::gcnFormatName(h.format));
            pb::writeBmp(out, rgba, h.width, h.height);
            ++exported;
        }
    }
    std::cout << std::format("textures: {} headers (class 32:1), {} resolved to their data, {} exported, {} not decoded\n",
                             headers, resolved, exported, decodeFail);
    for (const auto& [k, n] : census) std::cout << std::format("  {:>8}  {}\n", n, k);
    std::cout << "formats:\n";
    for (const auto& [f, n] : formats) std::cout << std::format("  {:>8}  {} ({})\n", n, as::gcnFormatName(f), f);
    return 0;
}

// Printable form of decoded text: ASCII as is, everything else as \xNN, so special characters
// (for example button-icon code points) are visible.
std::string escaped(const std::string& s) {
    std::string out;
    for (const char ch : s) {
        const auto c = static_cast<unsigned char>(ch);
        if (c >= 0x20 && c < 0x7F && c != '\\') out.push_back(ch);
        else out += std::format("\\x{:02x}", c);
    }
    return out;
}

// Searches decoded language string tables. Research aid; writes nothing.
int runFindString(const Options& opt, const pb::assets::PackageCatalog& catalog,
                  pb::assets::BlockDecompressor* decompressor) {
    namespace as = pb::assets;
    std::size_t packages = 0, tables = 0, strings = 0, hits = 0;
    std::vector<std::byte> data;
    // "@icons": census of formatted parts (code -> uses, one example string) instead of a search.
    const bool census = opt.findString == "@icons";
    struct IconUse {
        std::size_t count = 0;
        std::string example, partText;
        std::vector<std::string> examples;
    };
    std::map<std::uint16_t, IconUse> icons;
    for (const as::PackageInfo* info : as::newestGenerations(catalog)) {
        const std::string file = info->path.filename().string();
        if (!opt.nameFilter.empty() && file.find(opt.nameFilter) == std::string::npos) continue;
        as::Package pkg;
        std::string err;
        if (!pkg.open(info->path, err)) continue;
        ++packages;
        const auto resolver = catalog.resolverFor(pkg.header());
        for (std::uint32_t e = 0; e < pkg.entries().size(); ++e) {
            const as::PackageEntry& entry = pkg.entries()[e];
            if (entry.size < 0x58 || entry.type() == 8) continue;
            if (pkg.readEntry(e, data, resolver, decompressor) != as::ReadStatus::Ok) continue;
            const auto table = as::parseStringTable(data);
            if (!table) continue;
            ++tables;
            strings += table->strings.size();
            if (census) {
                for (std::size_t i = 0; i < table->strings.size(); ++i) {
                    const auto& s = table->strings[i];
                    for (std::uint32_t p = 0; p < s.partCount; ++p) {
                        const as::StringPart& part = table->parts[s.firstPart + p];
                        if (part.formatRel == 0) continue;
                        IconUse& u = icons[part.shift];
                        const std::string full = table->text(i);
                        if (u.count++ == 0) {
                            u.example = full;
                            u.partText = part.text;
                        }
                        // Up to 10 distinct examples that are plain ASCII apart from icon bytes
                        // (in practice: the English ones), each icon shown as <E0xx>.
                        bool english = true;
                        std::string shown;
                        for (std::uint32_t q = 0; q < s.partCount && english; ++q) {
                            const as::StringPart& pp = table->parts[s.firstPart + q];
                            if (pp.formatRel != 0 && pp.text.size() == 1) {
                                const auto stored = static_cast<std::uint8_t>(static_cast<std::uint8_t>(pp.text[0]) - pp.shift);
                                shown += std::format("<{:04X}>", static_cast<std::uint16_t>(pp.shift + stored));
                                continue;
                            }
                            for (const char ch : pp.text) {
                                const auto c = static_cast<unsigned char>(ch);
                                if (c == '\n') shown += " / ";
                                else if (c < 0x20 || c >= 0x7F) english = false;
                                else shown.push_back(ch);
                            }
                        }
                        if (english && u.examples.size() < 10 && shown.size() < 110 &&
                            std::find(u.examples.begin(), u.examples.end(), shown) == u.examples.end()) {
                            u.examples.push_back(shown);
                        }
                    }
                }
                continue;
            }
            for (std::size_t i = 0; i < table->strings.size(); ++i) {
                const std::string text = table->text(i);
                if (text.find(opt.findString) == std::string::npos) continue;
                if (++hits > 40) continue;
                std::cout << std::format("{} entry {} string {}: \"{}\"\n", file, e, i, escaped(text));
                const auto& s = table->strings[i];
                for (std::uint32_t p = 0; p < s.partCount; ++p) {
                    const as::StringPart& part = table->parts[s.firstPart + p];
                    std::cout << std::format("    part {}: shift {} chars {} format {} u10 0x{:08x} \"{}\"\n", p, part.shift,
                                             part.charCount, part.formatRel != 0 ? "yes" : "no", part.unknown10,
                                             escaped(part.text));
                }
            }
        }
    }
    for (const auto& [code, use] : icons) {
        std::string ex = escaped(use.example);
        if (ex.size() > 90) ex.resize(90);
        std::cout << std::format("code 0x{:04x} x{:<5} part \"{}\"  e.g. \"{}\"\n", code, use.count, escaped(use.partText), ex);
        if (code >= 0xdf00) {
            for (const std::string& s : use.examples) std::cout << "      " << s << "\n";
        }
    }
    std::cout << std::format("find-string: {} packages, {} string tables, {} strings, {} matches{}\n", packages, tables,
                             strings, hits, hits > 40 ? " (first 40 shown)" : "");
    return 0;
}

}  // namespace

int runPackageSummary(const Options& opt) {
    namespace as = pb::assets;
    const as::PackageCatalog catalog = as::PackageCatalog::scan(opt.packagesDir);
    if (opt.findText.empty() && opt.findString.empty() && opt.exportTextures < 0) std::cout << catalog.summary();
    if (catalog.packages().empty()) return 2;
    bool decFailed = false;
    auto decompressor = loadDecompressor(opt, decFailed);
    if (decFailed) return 2;
    if (!opt.findText.empty()) return runFindText(opt, catalog, decompressor.get());
    if (!opt.findString.empty()) return runFindString(opt, catalog, decompressor.get());
    if (opt.exportTextures >= 0) return runTextures(opt, catalog, decompressor.get());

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
