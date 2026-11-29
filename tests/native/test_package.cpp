// Package tests use SYNTHETIC packages built here from the documented layout;
// no game data is embedded in the repository.
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "pb/package.h"
#include "pb/package_catalog.h"
#include "pb/package_header.h"
#include "pb/sha1.h"
#include "pb_test.h"

using namespace pb::assets;
namespace fs = std::filesystem;

namespace {

using Bytes = std::vector<std::byte>;

void w16(Bytes& b, std::size_t off, std::uint16_t v) {
    b[off] = static_cast<std::byte>(v & 0xFF);
    b[off + 1] = static_cast<std::byte>(v >> 8);
}
void w32(Bytes& b, std::size_t off, std::uint32_t v) {
    w16(b, off, static_cast<std::uint16_t>(v & 0xFFFF));
    w16(b, off + 2, static_cast<std::uint16_t>(v >> 16));
}
void wsha(Bytes& b, std::size_t off, const pb::Sha1Digest& d) {
    for (std::size_t i = 0; i < d.size(); ++i) b[off + i] = static_cast<std::byte>(d[i]);
}
std::size_t ru(std::size_t x) { return (x + 0x7FF) & ~std::size_t{0x7FF}; }

struct SynthEntry {
    std::uint32_t classTag;
    std::uint32_t block;
    std::uint32_t offset;  // bytes, multiple of 16
    std::uint32_t size;
};
struct SynthBlock {
    Bytes data;                // stored bytes (empty when owned by another file)
    std::uint16_t generation;
    std::uint16_t flags;
    std::uint32_t foreignOffset = 0;      // used when generation != own
    std::uint32_t foreignSize = 0;
    pb::Sha1Digest foreignSha{};
};

// Builds a complete, internally consistent package image.
struct SynthSymbol {
    std::uint32_t tag;
    std::uint32_t classTag;
    std::string name;
};

Bytes buildPackage(std::uint16_t id, std::uint16_t gen, std::uint16_t lang, std::uint32_t build,
                   const std::vector<SynthEntry>& entries, const std::vector<SynthBlock>& blocks,
                   std::vector<std::uint32_t>* blockOffsetsOut = nullptr,
                   const std::vector<SynthSymbol>& symbols = {}) {
    Bytes st(symbols.size() * 0x44);
    for (std::size_t i = 0; i < symbols.size(); ++i) {
        w32(st, i * 0x44, symbols[i].tag);
        w32(st, i * 0x44 + 4, symbols[i].classTag);
        std::memcpy(st.data() + i * 0x44 + 8, symbols[i].name.data(),
                    std::min<std::size_t>(symbols[i].name.size(), 60));
    }
    const std::size_t entOff = 0x1000 + ru(st.size());
    const std::size_t blkOff = entOff + ru(entries.size() * 16);
    std::size_t dataOff = blkOff + ru(blocks.size() * 32);

    Bytes et(entries.size() * 16), bt(blocks.size() * 32), payload;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const SynthEntry& e = entries[i];
        w32(et, i * 16, e.classTag);
        const std::uint64_t loc = std::uint64_t{e.block} | (std::uint64_t{e.offset / 16} << 14) |
                                  (std::uint64_t{e.size} << 28);
        w32(et, i * 16 + 8, static_cast<std::uint32_t>(loc));
        w32(et, i * 16 + 12, static_cast<std::uint32_t>(loc >> 32));
    }
    for (std::size_t i = 0; i < blocks.size(); ++i) {
        const SynthBlock& b = blocks[i];
        const bool own = b.generation == gen;
        const auto off = static_cast<std::uint32_t>(dataOff + payload.size());
        w32(bt, i * 32, own ? off : b.foreignOffset);
        w32(bt, i * 32 + 4, own ? static_cast<std::uint32_t>(b.data.size()) : b.foreignSize);
        w16(bt, i * 32 + 8, b.generation);
        w16(bt, i * 32 + 10, b.flags);
        wsha(bt, i * 32 + 12, own ? pb::sha1(b.data) : b.foreignSha);
        if (blockOffsetsOut) blockOffsetsOut->push_back(own ? off : b.foreignOffset);
        if (own) payload.insert(payload.end(), b.data.begin(), b.data.end());
    }

    Bytes img(dataOff + payload.size());
    w16(img, 0x00, kPackageMagic);
    w16(img, 0x02, kPackageFormatVersion);
    w16(img, 0x04, id);
    w16(img, 0x06, 1);
    w32(img, 0x10, 1492041600u);
    w32(img, 0x18, build);
    w16(img, 0x20, gen);
    w16(img, 0x22, lang);
    const std::string bs = "synthetic test build " + std::to_string(build);
    std::memcpy(img.data() + 0x24, bs.data(), bs.size());
    w32(img, 0xb0, 0x800);
    w32(img, 0xb4, static_cast<std::uint32_t>(entries.size()));
    w32(img, 0xb8, static_cast<std::uint32_t>(entOff));
    wsha(img, 0xbc, pb::sha1(et));
    w32(img, 0xd0, static_cast<std::uint32_t>(blocks.size()));
    w32(img, 0xd4, static_cast<std::uint32_t>(blkOff));
    wsha(img, 0xd8, pb::sha1(bt));
    w32(img, 0x13c, static_cast<std::uint32_t>(img.size()));
    if (!symbols.empty()) {
        w32(img, 0xec, static_cast<std::uint32_t>(symbols.size()));
        w32(img, 0xf0, 0x1000);
        wsha(img, 0xf4, pb::sha1(st));
        std::memcpy(img.data() + 0x1000, st.data(), st.size());
    }
    std::memcpy(img.data() + entOff, et.data(), et.size());
    std::memcpy(img.data() + blkOff, bt.data(), bt.size());
    std::memcpy(img.data() + dataOff, payload.data(), payload.size());
    return img;
}

Bytes pattern(std::size_t n, unsigned seed) {
    Bytes b(n);
    for (std::size_t i = 0; i < n; ++i) b[i] = static_cast<std::byte>((i * 31 + seed) & 0xFF);
    return b;
}

void writeFile(const fs::path& p, const Bytes& b) {
    std::ofstream out(p, std::ios::binary);
    out.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

fs::path freshDir(const char* name) {
    const fs::path dir = fs::temp_directory_path() / name;
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    return dir;
}

Bytes minimalPackage(std::uint16_t id, std::uint16_t gen, std::uint16_t lang, std::uint32_t build) {
    return buildPackage(id, gen, lang, build, {{0xFFFFFFFFu, 0, 0, 16}}, {{pattern(16, id), gen, 0}});
}

}  // namespace

PB_TEST(sha1_known_vectors) {
    const auto hex = [](const char* s) {
        return pb::toHex(pb::sha1(std::as_bytes(std::span(s, std::strlen(s)))));
    };
    PB_CHECK(hex("") == "da39a3ee5e6b4b0d3255bfef95601890afd80709");
    PB_CHECK(hex("abc") == "a9993e364706816aba3e25717850c26c9cd0d89d");
    PB_CHECK(hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
             "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
    const std::string million(1000000, 'a');
    PB_CHECK(pb::toHex(pb::sha1(std::as_bytes(std::span(million)))) ==
             "34aa973cd4c4daa4f61eeb2bdbad27316534016f");
    // Lengths around the padding boundary (55/56/63/64 bytes).
    PB_CHECK(pb::toHex(pb::sha1(std::as_bytes(std::span(million.data(), 55)))) ==
             "c1c8bbdc22796e28c0e15163d20899b65621d65a");
    PB_CHECK(pb::toHex(pb::sha1(std::as_bytes(std::span(million.data(), 56)))) ==
             "c2db330f6083854c99d4b5bfb6e8f29f201be699");
    PB_CHECK(pb::toHex(pb::sha1(std::as_bytes(std::span(million.data(), 64)))) ==
             "0098ba824b5c16427bd7a1122a5a442a25ec644d");
}

PB_TEST(package_header_parses_fields) {
    const Bytes img = minimalPackage(0x01a3, 2, 6, 12345);
    const auto h = parsePackageHeader(img);
    PB_CHECK(h.has_value());
    if (!h) return;
    PB_CHECK(h->isD1Ps4());
    PB_CHECK(h->packageId == 0x01a3);
    PB_CHECK(h->patchId == 2);
    PB_CHECK(h->languageId == 6);
    PB_CHECK(h->buildId == 12345);
    PB_CHECK(h->buildTime == 1492041600u);
    PB_CHECK(h->buildString == "synthetic test build 12345");
    PB_CHECK(h->entries.count == 1 && h->entries.offset == 0x1000);
    PB_CHECK(h->blocks.count == 1 && h->blocks.offset == 0x1800);
    PB_CHECK(h->symbols.count == 0);
    PB_CHECK(h->totalSize == img.size());
}

PB_TEST(package_header_rejects_truncated_and_binary_garbage) {
    Bytes img = minimalPackage(1, 0, 0, 1);
    PB_CHECK(!parsePackageHeader(std::span(img.data(), 0x13f)).has_value());
    Bytes garbage = img;
    garbage[0x24] = static_cast<std::byte>(0x01);  // non-printable build string
    PB_CHECK(!parsePackageHeader(garbage).has_value());
    Bytes other = img;
    other[2] = static_cast<std::byte>(0x08);  // different format version
    const auto h = parsePackageHeader(other);
    PB_CHECK(h.has_value() && !h->isD1Ps4());
}

PB_TEST(package_file_name_shapes) {
    const auto a = parsePackageFileName("ps4_arch_cabal_0059_2.pkg");
    PB_CHECK(a.has_value());
    if (a) {
        PB_CHECK(a->platform == "ps4");
        PB_CHECK(a->name == "arch_cabal");
        PB_CHECK(a->hasPackageId && a->packageId == 0x0059);
        PB_CHECK(a->language.empty());
        PB_CHECK(a->patchId == 2);
    }
    const auto b = parsePackageFileName("ps4_cinematic_queen_activ_0204_jpn_1.pkg");
    PB_CHECK(b.has_value());
    if (b) {
        PB_CHECK(b->name == "cinematic_queen_activ");
        PB_CHECK(b->packageId == 0x0204);
        PB_CHECK(b->language == "jpn");
        PB_CHECK(b->patchId == 1);
    }
    const auto c = parsePackageFileName("ps4_ui_startup_unp3_0.pkg");
    PB_CHECK(c.has_value());
    if (c) {
        PB_CHECK(c->name == "ui_startup");
        PB_CHECK(!c->hasPackageId);
        PB_CHECK(c->variant == "unp3");
    }
    PB_CHECK(languageIdForSuffix("jpn") == 6);
    PB_CHECK(languageIdForSuffix("xx") == 0);
    PB_CHECK(!parsePackageFileName("readme.txt").has_value());
    PB_CHECK(!parsePackageFileName("ps4_0059_2.pkg").has_value());
    PB_CHECK(!parsePackageFileName("ps4_name_zzzz_2.pkg").has_value());
}

PB_TEST(package_tag_round_trip) {
    const std::uint32_t tag = makeTag(0x016b, 1723);
    PB_CHECK(tagPackageId(tag) == 0x016b);
    PB_CHECK(tagEntryIndex(tag) == 1723);
}

PB_TEST(package_open_verifies_tables_and_reads_entries) {
    const fs::path dir = freshDir("pb_package_test");
    // Block 0 and 1 uncompressed; entry 1 spans both; block 2 flagged compressed.
    const Bytes b0 = pattern(0x40, 1), b1 = pattern(0x30, 2), b2 = pattern(0x20, 3);
    const Bytes img = buildPackage(
        0x0010, 0, 0, 100,
        {{0xFFFFFFFFu, 0, 0x10, 0x20},   // inside block 0
         {0xFFFFFFFFu, 0, 0x30, 0x30},   // 0x10 from block 0 + 0x20 from block 1
         {0xFFFFFFFFu, 2, 0, 0x10},      // compressed
         {0xFFFFFFFFu, 0, 0, 0}},        // no data
        {{b0, 0, 0}, {b1, 0, 0}, {b2, 0, 1}});
    writeFile(dir / "ps4_alpha_0010_0.pkg", img);

    Package pkg;
    std::string err;
    PB_CHECK(pkg.open(dir / "ps4_alpha_0010_0.pkg", err));
    PB_CHECK(pkg.verification().ok());
    PB_CHECK(pkg.entries().size() == 4 && pkg.blocks().size() == 3);
    PB_CHECK(pkg.entries()[1].offsetInBlock == 0x30 && pkg.entries()[1].size == 0x30);

    Bytes out;
    PB_CHECK(pkg.readEntry(0, out) == ReadStatus::Ok);
    PB_CHECK(out == Bytes(b0.begin() + 0x10, b0.begin() + 0x30));
    PB_CHECK(pkg.readEntry(1, out) == ReadStatus::Ok);
    Bytes expect(b0.begin() + 0x30, b0.end());
    expect.insert(expect.end(), b1.begin(), b1.begin() + 0x20);
    PB_CHECK(out == expect);
    PB_CHECK(pkg.readEntry(2, out) == ReadStatus::CompressedBlock);
    PB_CHECK(pkg.entryStartsCompressed(2) && !pkg.entryStartsCompressed(0));
    PB_CHECK(pkg.readEntry(3, out) == ReadStatus::NoData);
    PB_CHECK(pkg.readEntry(99, out) == ReadStatus::OutOfRange);
    // Stored bytes of a compressed block are still readable and hash-checked.
    PB_CHECK(pkg.readStoredBlock(2, out) == ReadStatus::Ok && out == b2);

    std::error_code ec;
    fs::remove_all(dir, ec);
}

PB_TEST(package_named_tags_and_entry_classes) {
    const fs::path dir = freshDir("pb_package_symbols_test");
    // Entry words: 8:21 (Wwise stream) and 32:1 (Texture2D header) with
    // middle bits set, to check they do not leak into type/subtype.
    std::vector<SynthEntry> entries = {{0xFFFFFFFFu, 0, 0, 16}, {0xFFFFFFFFu, 0, 16, 16}};
    const std::string longName(70, 'n');  // longer than the 60-byte field
    Bytes img = buildPackage(0x0172, 0, 0, 100, entries, {{pattern(32, 4), 0, 0}}, nullptr,
                             {{makeTag(0x0172, 0), 0x80800341u, "client_bootstrap_patchable"},
                              {makeTag(0x0172, 1), 0x8080052eu, longName}});
    const std::size_t entOff = 0x1800;  // 0x1000 + one 0x800 page of symbols
    w32(img, entOff + 4, (21u << 24) | (0x15u << 16) | 8u);
    w32(img, entOff + 16 + 4, (1u << 24) | (0x0Au << 16) | 32u);
    // The entry table changed, so its digest in the header must be refreshed.
    wsha(img, 0xbc, pb::sha1(std::span(img.data() + entOff, entries.size() * 16)));
    writeFile(dir / "ps4_client_bootstrap_patchabl_0172_0.pkg", img);

    Package pkg;
    std::string err;
    PB_CHECK(pkg.open(dir / "ps4_client_bootstrap_patchabl_0172_0.pkg", err));
    PB_CHECK(pkg.verification().ok());
    PB_CHECK(pkg.namedTags().size() == 2);
    if (pkg.namedTags().size() == 2) {
        PB_CHECK(pkg.namedTags()[0].name == "client_bootstrap_patchable");
        PB_CHECK(pkg.namedTags()[0].classTag == 0x80800341u);
        PB_CHECK(tagPackageId(pkg.namedTags()[0].tag) == 0x0172);
        PB_CHECK(pkg.namedTags()[1].name.size() == 60);  // clamped to the field
    }
    PB_CHECK(pkg.entries()[0].type() == 8 && pkg.entries()[0].subtype() == 21);
    PB_CHECK(pkg.entries()[0].middleBits() == 0x1500);
    PB_CHECK(pkg.entries()[1].type() == 32 && pkg.entries()[1].subtype() == 1);
    PB_CHECK(std::string(describeResourceClass(8, 21).label) == "Wwise stream");
    PB_CHECK(describeResourceClass(200, 200).label == nullptr);

    std::error_code ec;
    fs::remove_all(dir, ec);
}

PB_TEST(package_detects_corruption) {
    const fs::path dir = freshDir("pb_package_corrupt_test");
    std::vector<std::uint32_t> offsets;
    Bytes img = buildPackage(0x0011, 0, 0, 100, {{0xFFFFFFFFu, 0, 0, 0x20}},
                             {{pattern(0x20, 9), 0, 0}}, &offsets);

    Bytes payloadFlip = img;
    payloadFlip[offsets[0] + 5] ^= static_cast<std::byte>(0x01);
    writeFile(dir / "payload.pkg", payloadFlip);
    Package a;
    std::string err;
    PB_CHECK(a.open(dir / "payload.pkg", err));
    PB_CHECK(a.verification().ok());  // tables are intact
    Bytes out;
    PB_CHECK(a.readEntry(0, out) == ReadStatus::HashMismatch);

    Bytes tableFlip = img;
    tableFlip[0x1000] ^= static_cast<std::byte>(0x01);  // entry table byte
    writeFile(dir / "table.pkg", tableFlip);
    Package b;
    PB_CHECK(b.open(dir / "table.pkg", err));
    PB_CHECK(!b.verification().entryTableHash && b.verification().blockTableHash);
    PB_CHECK(!b.verification().ok());

    Bytes truncated(img.begin(), img.begin() + 0x1200);
    writeFile(dir / "trunc.pkg", truncated);
    Package c;
    PB_CHECK(!c.open(dir / "trunc.pkg", err));

    std::error_code ec;
    fs::remove_all(dir, ec);
}

PB_TEST(package_catalog_scan_and_generation_chain) {
    const fs::path dir = freshDir("pb_catalog_test");
    // Generation 0 owns the payload; generation 1 restates the tables and
    // points its block at generation 0's file.
    const Bytes data = pattern(0x40, 7);
    std::vector<std::uint32_t> gen0Offsets;
    const Bytes gen0 = buildPackage(0x0010, 0, 0, 100, {{0xFFFFFFFFu, 0, 0, 0x40}},
                                    {{data, 0, 0}}, &gen0Offsets);
    SynthBlock foreign{{}, 0, 0, gen0Offsets[0], 0x40, pb::sha1(data)};
    const Bytes gen1 = buildPackage(0x0010, 1, 0, 200, {{0xFFFFFFFFu, 0, 0x10, 0x20}}, {foreign});
    writeFile(dir / "ps4_alpha_0010_0.pkg", gen0);
    writeFile(dir / "ps4_alpha_0010_1.pkg", gen1);
    writeFile(dir / "ps4_beta_0011_en_0.pkg", minimalPackage(0x0011, 0, 1, 100));
    writeFile(dir / "ps4_wrong_0012_0.pkg", minimalPackage(0x0099, 0, 0, 100));  // id mismatch
    {
        std::ofstream junk(dir / "ps4_junk_0013_0.pkg", std::ios::binary);
        junk << "not a package";
    }

    const auto cat = PackageCatalog::scan(dir);
    PB_CHECK(cat.packages().size() == 4);
    PB_CHECK(cat.rejected().size() == 1);
    PB_CHECK(cat.inconsistentCount() == 1);
    PB_CHECK(cat.distinctPackageIds() == 3);
    PB_CHECK(cat.newestBuildId() == 200);
    PB_CHECK(cat.builds().size() == 2);
    PB_CHECK(cat.summary().find("newest content build: 200") != std::string::npos);
    PB_CHECK(cat.findGeneration(0x0010, 0, 0).filename() == "ps4_alpha_0010_0.pkg");
    PB_CHECK(cat.findGeneration(0x0010, 0, 5).empty());
    PB_CHECK(cat.findGeneration(0x0011, 0, 0).empty());  // only the "en" variant exists

    Package pkg;
    std::string err;
    PB_CHECK(pkg.open(dir / "ps4_alpha_0010_1.pkg", err));
    Bytes out;
    PB_CHECK(pkg.readEntry(0, out) == ReadStatus::GenerationMissing);  // no resolver
    PB_CHECK(pkg.readEntry(0, out, cat.resolverFor(pkg.header())) == ReadStatus::Ok);
    PB_CHECK(out == Bytes(data.begin() + 0x10, data.begin() + 0x30));

    std::error_code ec;
    fs::remove_all(dir, ec);
}
