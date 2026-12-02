// Platinum Banner - Tiger package (.pkg) container header, Destiny 1 PS4.
//
// PROVENANCE AND CONFIDENCE
// The layout below is documented by the upstream d1preservation project
// (third_party/d1preservation/design/content-and-packages.md section 2), which
// derived it from PS4 app 01.29 and validated it on a 1,647-file corpus. This
// is an independent C++ implementation of those documented facts.
//
// It was re-verified here on the supplied 2,105-file data set (content builds
// 41345..56578) with tools/verify_pkg_layout.py and by the `gamedata_*` tests:
// magic/version, size field, layout arithmetic and all table SHA-1 digests
// matched in 2,105/2,105 files. Fields marked [U] have unknown meaning and are
// carried raw.
//
//   0x00 u16  magic 0x0018              0x02 u16  format version 7
//   0x04 u16  package id                0x06 u16  type/flag [U]
//   0x08 u64  guid                      0x10 u32  build time (Unix)
//   0x18 u32  content build             0x1c u32  content revision
//   0x20 u16  generation (patch layer)  0x22 u16  localisation id
//   0x24 char[0x80] build string
//   0xa4 u32  [U] bitmask               0xa8 u32  [U] hash
//   0xb0 u32  signature offset (0x800; RSA-2048 over SHA-256 of the header -
//             NOT verified or needed by this reader)
//   0xb4 {u32 count; u32 offset; u8 sha1[20]}  entry table  (16-byte records)
//   0xd0 {u32 count; u32 offset; u8 sha1[20]}  block table  (32-byte records)
//   0xec {u32 count; u32 offset; u8 sha1[20]}  symbol table (0x44-byte records)
//   0x13c u32 total file size
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "pb/sha1.h"

namespace pb::assets {

inline constexpr std::size_t kPackageHeaderSize = 0x140;
inline constexpr std::uint16_t kPackageMagic = 0x0018;
inline constexpr std::uint16_t kPackageFormatVersion = 7;
inline constexpr std::size_t kEntryRecordSize = 0x10;
inline constexpr std::size_t kBlockRecordSize = 0x20;
inline constexpr std::size_t kSymbolRecordSize = 0x44;
inline constexpr std::uint32_t kMaxEntries = 0x2000;  // 13-bit tag index

struct TableRef {
    std::uint32_t count = 0;
    std::uint32_t offset = 0;
    Sha1Digest sha1{};
};

struct PackageHeader {
    std::uint16_t magic = 0;
    std::uint16_t formatVersion = 0;
    std::uint16_t packageId = 0;
    std::uint16_t typeFlag = 0;  // [U]
    std::uint64_t guid = 0;
    std::uint32_t buildTime = 0;
    std::uint32_t buildId = 0;
    std::uint32_t contentRevision = 0;
    std::uint16_t patchId = 0;     // "generation"
    std::uint16_t languageId = 0;  // 0 = neutral
    std::string buildString;
    std::uint32_t unknownA4 = 0;  // [U]
    std::uint32_t unknownA8 = 0;  // [U]
    std::uint32_t signatureOffset = 0;
    TableRef entries;
    TableRef blocks;
    TableRef symbols;
    std::uint32_t totalSize = 0;

    bool isD1Ps4() const { return magic == kPackageMagic && formatVersion == kPackageFormatVersion; }
};

// Returns nullopt if the buffer is shorter than kPackageHeaderSize or the
// build string is not printable ASCII. Does not require the D1 magic; check
// isD1Ps4().
std::optional<PackageHeader> parsePackageHeader(std::span<const std::byte> bytes);

// Parsed form of a package file name. Three shapes occur in the supplied data:
//   ps4_<name>_<id hex4>_<patch>.pkg
//   ps4_<name>_<id hex4>_<lang>_<patch>.pkg   lang in en fr it de sp jpn pt
//   ps4_<name>_<variant>_<patch>.pkg          variant in unpatchable unp3 unp4
//                                             (9 files; no id in the name)
struct PackageFileName {
    std::string platform;  // "ps4"
    std::string name;      // e.g. "arch_cabal"
    bool hasPackageId = false;
    std::uint16_t packageId = 0;
    std::string language;  // empty when not localised
    std::string variant;   // empty unless the name carries no id
    std::uint16_t patchId = 0;
};

std::optional<PackageFileName> parsePackageFileName(const std::string& fileName);

// Header languageId for a file-name language suffix (en=1 fr=2 it=3 de=4 sp=5
// jpn=6 pt=7; zero exceptions in the supplied data). Returns 0 if unknown.
std::uint16_t languageIdForSuffix(std::string_view suffix);

}  // namespace pb::assets
