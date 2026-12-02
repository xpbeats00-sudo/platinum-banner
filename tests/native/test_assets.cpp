// Asset-pipeline tests: RIFF/WAVE metadata, the decompressor plumbing (with a
// synthetic codec defined here - no Oodle involved), and the optional runtime
// loader's failure paths. No game data is used.
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "pb/asset_reports.h"
#include "pb/oodle_runtime.h"
#include "pb/package.h"
#include "pb/package_catalog.h"
#include "pb/riff.h"
#include "pb/sha1.h"
#include "pb_test.h"

using namespace pb::assets;
namespace fs = std::filesystem;

namespace {

using Bytes = std::vector<std::byte>;

void put16(Bytes& b, std::uint16_t v) {
    b.push_back(static_cast<std::byte>(v & 0xFF));
    b.push_back(static_cast<std::byte>(v >> 8));
}
void put32(Bytes& b, std::uint32_t v) {
    put16(b, static_cast<std::uint16_t>(v & 0xFFFF));
    put16(b, static_cast<std::uint16_t>(v >> 16));
}
void putTag(Bytes& b, const char* t) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::byte>(t[i]));
}
void w16(Bytes& b, std::size_t o, std::uint16_t v) {
    b[o] = static_cast<std::byte>(v & 0xFF);
    b[o + 1] = static_cast<std::byte>(v >> 8);
}
void w32(Bytes& b, std::size_t o, std::uint32_t v) {
    w16(b, o, static_cast<std::uint16_t>(v & 0xFFFF));
    w16(b, o + 2, static_cast<std::uint16_t>(v >> 16));
}
void wsha(Bytes& b, std::size_t o, const pb::Sha1Digest& d) {
    for (std::size_t i = 0; i < d.size(); ++i) b[o + i] = static_cast<std::byte>(d[i]);
}

Bytes makeWave(std::uint16_t tag, std::uint16_t ch, std::uint32_t rate, std::uint32_t dataBytes,
               bool extraChunk) {
    Bytes b;
    putTag(b, "RIFF");
    put32(b, 0);  // patched below
    putTag(b, "WAVE");
    putTag(b, "fmt ");
    put32(b, 18);
    put16(b, tag);
    put16(b, ch);
    put32(b, rate);
    put32(b, rate * ch * 2);
    put16(b, static_cast<std::uint16_t>(ch * 2));
    put16(b, 16);
    put16(b, 0);  // cbSize
    if (extraChunk) {
        putTag(b, "smpl");
        put32(b, 3);  // odd size: padded to 4
        b.push_back(std::byte{1});
        b.push_back(std::byte{2});
        b.push_back(std::byte{3});
        b.push_back(std::byte{0});
    }
    putTag(b, "data");
    put32(b, dataBytes);
    b.resize(b.size() + dataBytes, std::byte{0x11});
    w32(b, 4, static_cast<std::uint32_t>(b.size() - 8));
    return b;
}

// Synthetic "codec": stored = plain XOR 0x5A. It also insists on being asked
// for the exact decoded size, like the real runtime.
class XorDecompressor final : public BlockDecompressor {
public:
    explicit XorDecompressor(std::size_t expected) : expected_(expected) {}
    bool decompress(std::span<const std::byte> stored, std::span<std::byte> out) override {
        ++calls;
        lastOutSize = out.size();
        if (failAlways || out.size() != expected_ || stored.size() > out.size()) return false;
        std::memset(out.data(), 0, out.size());
        for (std::size_t i = 0; i < stored.size(); ++i) out[i] = stored[i] ^ std::byte{0x5A};
        return true;
    }
    std::string name() const override { return "xor-test"; }
    int calls = 0;
    std::size_t lastOutSize = 0;
    bool failAlways = false;

private:
    std::size_t expected_;
};

// One compressed block holding two entries; second entry ends at 0x4010, so
// the decoded size is 0x8000 (rounded up to the 0x4000 quantum).
Bytes buildCompressedPackage(const Bytes& plain) {
    Bytes stored(plain.size());
    for (std::size_t i = 0; i < plain.size(); ++i) stored[i] = plain[i] ^ std::byte{0x5A};
    const std::size_t entOff = 0x1000, blkOff = 0x1800, dataOff = 0x2000;
    Bytes img(dataOff + stored.size());
    w16(img, 0x00, kPackageMagic);
    w16(img, 0x02, kPackageFormatVersion);
    w16(img, 0x04, 0x0020);
    w32(img, 0x18, 1);
    const char* bs = "synthetic compressed";
    std::memcpy(img.data() + 0x24, bs, std::strlen(bs));
    w32(img, 0xb0, 0x800);
    // entries: [0] offset 0 size 0x20, [1] offset 0x4000 size 0x10
    Bytes et(32);
    const std::uint64_t loc0 = 0 | (0ull << 14) | (0x20ull << 28);
    const std::uint64_t loc1 = 0 | ((0x4000ull / 16) << 14) | (0x10ull << 28);
    w32(et, 0, 0xFFFFFFFFu);
    w32(et, 8, static_cast<std::uint32_t>(loc0));
    w32(et, 12, static_cast<std::uint32_t>(loc0 >> 32));
    w32(et, 16, 0xFFFFFFFFu);
    w32(et, 24, static_cast<std::uint32_t>(loc1));
    w32(et, 28, static_cast<std::uint32_t>(loc1 >> 32));
    Bytes bt(32);
    w32(bt, 0, static_cast<std::uint32_t>(dataOff));
    w32(bt, 4, static_cast<std::uint32_t>(stored.size()));
    w16(bt, 8, 0);
    w16(bt, 10, 1);  // compressed
    wsha(bt, 12, pb::sha1(stored));
    w32(img, 0xb4, 2);
    w32(img, 0xb8, static_cast<std::uint32_t>(entOff));
    wsha(img, 0xbc, pb::sha1(et));
    w32(img, 0xd0, 1);
    w32(img, 0xd4, static_cast<std::uint32_t>(blkOff));
    wsha(img, 0xd8, pb::sha1(bt));
    w32(img, 0x13c, static_cast<std::uint32_t>(img.size()));
    std::memcpy(img.data() + entOff, et.data(), et.size());
    std::memcpy(img.data() + blkOff, bt.data(), bt.size());
    std::memcpy(img.data() + dataOff, stored.data(), stored.size());
    return img;
}

}  // namespace

PB_TEST(riff_wave_metadata) {
    const Bytes w = makeWave(0xFFFF, 2, 48000, 1000, true);
    const auto info = parseWave(w);
    PB_CHECK(info.has_value());
    if (!info) return;
    PB_CHECK(info->sizeConsistent);
    PB_CHECK(info->hasFmt && info->formatTag == 0xFFFF && info->channels == 2);
    PB_CHECK(info->sampleRate == 48000 && info->bitsPerSample == 16 && info->fmtSize == 18);
    PB_CHECK(info->hasData && info->dataSize == 1000);
    PB_CHECK(info->chunks.size() == 3 && info->chunks[1].id == "smpl" && info->chunks[2].id == "data");
    PB_CHECK_NEAR(info->estimatedSeconds(), 1000.0 / (48000.0 * 4.0), 1e-9);
    PB_CHECK(formatTagName(0x0001) == "PCM" && formatTagName(0xFFFF) == "0xFFFF");
}

PB_TEST(riff_rejects_non_wave_and_survives_truncation) {
    Bytes junk(64, std::byte{0});
    PB_CHECK(!parseWave(junk).has_value());
    Bytes w = makeWave(1, 1, 22050, 500, false);
    w.resize(40);  // cut inside the data chunk header region
    const auto info = parseWave(w);
    PB_CHECK(info.has_value());
    if (info) {
        PB_CHECK(!info->sizeConsistent);
        PB_CHECK(info->hasFmt);
    }
    Bytes lying = makeWave(1, 1, 22050, 10, false);
    w32(lying, lying.size() - 18, 0xFFFFFF00u);  // absurd data size: walk stops, no crash
    PB_CHECK(parseWave(lying).has_value());
}

PB_TEST(decompressor_plumbing_and_decoded_size_rule) {
    const fs::path dir = fs::temp_directory_path() / "pb_decomp_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    Bytes plain(0x4010);
    for (std::size_t i = 0; i < plain.size(); ++i) plain[i] = static_cast<std::byte>((i * 7) & 0xFF);
    {
        const Bytes img = buildCompressedPackage(plain);
        std::ofstream out(dir / "ps4_comp_0020_0.pkg", std::ios::binary);
        out.write(reinterpret_cast<const char*>(img.data()), static_cast<std::streamsize>(img.size()));
    }
    Package pkg;
    std::string err;
    PB_CHECK(pkg.open(dir / "ps4_comp_0020_0.pkg", err));
    PB_CHECK(pkg.verification().ok());
    PB_CHECK(pkg.decodedBlockSize(0) == 0x8000);
    PB_CHECK(pkg.decodedBlockSize(5) == kLogicalBlockSize);  // out of range -> full

    Bytes out;
    PB_CHECK(pkg.readEntry(1, out) == ReadStatus::CompressedBlock);
    XorDecompressor dec(0x8000);
    PB_CHECK(pkg.readEntry(1, out, {}, &dec) == ReadStatus::Ok);
    PB_CHECK(dec.lastOutSize == 0x8000);
    PB_CHECK(out == Bytes(plain.begin() + 0x4000, plain.begin() + 0x4010));
    PB_CHECK(pkg.readEntry(0, out, {}, &dec) == ReadStatus::Ok);
    PB_CHECK(out == Bytes(plain.begin(), plain.begin() + 0x20));

    // A backend that rejects the computed size is retried once at full size.
    XorDecompressor fullOnly(kLogicalBlockSize);
    PB_CHECK(pkg.readEntry(0, out, {}, &fullOnly) == ReadStatus::Ok);
    PB_CHECK(fullOnly.calls == 2 && fullOnly.lastOutSize == kLogicalBlockSize);

    XorDecompressor broken(0x8000);
    broken.failAlways = true;
    PB_CHECK(pkg.readEntry(0, out, {}, &broken) == ReadStatus::DecompressFailed);
    PB_CHECK(out.empty());
    fs::remove_all(dir, ec);
}

PB_TEST(oodle_runtime_loader_failure_paths) {
    std::string err;
    PB_CHECK(loadOodleRuntime("Z:/definitely/not/here/oo2core.dll", err) == nullptr);
    PB_CHECK(err.find("not found") != std::string::npos);
    // A real system DLL that does not export the function must be refused.
    err.clear();
    const fs::path sys = "C:/Windows/System32/version.dll";
    if (fs::exists(sys)) {
        PB_CHECK(loadOodleRuntime(sys, err) == nullptr);
        PB_CHECK(err.find("does not export") != std::string::npos);
    }
}

PB_TEST(newest_generation_selection_and_catalog_csv) {
    // Uses the compressed synthetic package twice as generations 0 and 1.
    const fs::path dir = fs::temp_directory_path() / "pb_catalog_csv_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    Bytes plain(0x4010, std::byte{1});
    Bytes g0 = buildCompressedPackage(plain);
    Bytes g1 = g0;
    w16(g1, 0x20, 1);  // generation 1 (header not covered by table hashes)
    for (const auto& [name, img] : {std::pair{"ps4_comp_0020_0.pkg", g0}, std::pair{"ps4_comp_0020_1.pkg", g1}}) {
        std::ofstream out(dir / name, std::ios::binary);
        out.write(reinterpret_cast<const char*>(img.data()), static_cast<std::streamsize>(img.size()));
    }
    const auto cat = PackageCatalog::scan(dir);
    const auto newest = newestGenerations(cat);
    PB_CHECK(newest.size() == 1 && newest[0]->header.patchId == 1);
    std::ostringstream csv;
    const auto s = exportEntryCatalog(cat, csv);
    PB_CHECK(s.packages == 1 && s.entries == 2 && s.entriesWithData == 2 && s.entriesStartCompressed == 2);
    const std::string text = csv.str();
    PB_CHECK(text.rfind("package,package_id,", 0) == 0);
    PB_CHECK(text.find("ps4_comp_0020_1.pkg,0x0020,1,0,1,") != std::string::npos);
    fs::remove_all(dir, ec);
}
