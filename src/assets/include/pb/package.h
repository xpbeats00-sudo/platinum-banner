// Platinum Banner - one opened Tiger package: header + entry/block tables.
// Read-only. Layout provenance: see pb/package_header.h.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <vector>

#include "pb/package_header.h"

namespace pb::assets {

// 16-byte entry record. `loc` is a packed u64:
//   bits  0..13 block index, bits 14..27 offset in block in 16-byte units,
//   bits 28..57 size in bytes.
struct PackageEntry {
    std::uint32_t classTag = 0;   // tag of this entry's class/type
    std::uint32_t unknown04 = 0;  // raw word at +0x04; see type()/subtype()
    std::uint32_t blockIndex = 0;
    std::uint32_t offsetInBlock = 0;  // bytes (already multiplied by 16)
    std::uint32_t size = 0;           // 0 = this package does not supply the entry

    // Decomposition of the +0x04 word as documented by the lizardpeter/destiny-1
    // research notes (spec/D1_TIGER_PACKAGE_v24.md) and re-checked here against
    // real data by tests (magic bytes of readable entries per class).
    constexpr std::uint8_t type() const { return static_cast<std::uint8_t>(unknown04 & 0xFF); }
    constexpr std::uint8_t subtype() const { return static_cast<std::uint8_t>(unknown04 >> 24); }
    // Bits 8..23: meaning unknown, carried raw.
    constexpr std::uint16_t middleBits() const {
        return static_cast<std::uint16_t>((unknown04 >> 8) & 0xFFFF);
    }
};

// Role label for a (type, subtype) pair; label is nullptr if none is recorded.
// Labels follow the lizardpeter/destiny-1 resource-class map and are that
// project's role names, not official engine names.
struct ResourceClassInfo {
    const char* label = nullptr;
};
ResourceClassInfo describeResourceClass(std::uint8_t type, std::uint8_t subtype);

// 32-byte block record.
struct PackageBlock {
    std::uint32_t fileOffset = 0;  // inside the OWNING generation's file
    std::uint32_t storedSize = 0;
    std::uint16_t generation = 0;  // which patch layer physically holds the bytes
    std::uint16_t flags = 0;       // bit 0 = Oodle-compressed
    Sha1Digest sha1{};             // of the STORED bytes

    bool compressed() const { return (flags & 1) != 0; }
};

// 0x44-byte named-tag (symbol) record: u32 tag, u32 class tag, char name[60].
// Layout per upstream documentation; verified here by table SHA-1 and by the
// tag's package id agreeing with the containing package on real data.
struct NamedTag {
    std::uint32_t tag = 0;
    std::uint32_t classTag = 0;
    std::string name;
};

inline constexpr std::uint32_t kLogicalBlockSize = 0x40000;

// Tag <-> (package id, entry index), per the documented encoding.
constexpr std::uint32_t makeTag(std::uint16_t packageId, std::uint32_t entryIndex) {
    return 0x80000000u | (((static_cast<std::uint32_t>(packageId) + 0x400u) & 0x3FFFu) << 13) |
           (entryIndex & 0x1FFFu);
}
constexpr std::uint16_t tagPackageId(std::uint32_t tag) {
    return static_cast<std::uint16_t>(((tag >> 13) & 0x3FFFu) - 0x400u);
}
constexpr std::uint32_t tagEntryIndex(std::uint32_t tag) { return tag & 0x1FFFu; }

// Decoded size granularity for a partially used compressed block (see
// Package::decodedBlockSize).
inline constexpr std::uint32_t kDecodedSizeQuantum = 0x4000;

enum class ReadStatus {
    Ok,
    NoData,              // entry size is 0 in this package
    OutOfRange,          // bad entry/block index or truncated file
    CompressedBlock,     // compressed and no decompressor was supplied
    GenerationMissing,   // the file holding the block's generation was not found
    HashMismatch,        // stored block bytes do not match the block SHA-1
    IoError,
    DecompressFailed,    // a decompressor was supplied but rejected the block
};

// Decoder for compressed blocks. The package reader never implements a codec
// itself; a backend is injected (see pb/oodle_runtime.h for the optional
// user-supplied runtime, and the tests for a synthetic one).
class BlockDecompressor {
public:
    virtual ~BlockDecompressor() = default;
    // Decode `stored` into exactly out.size() bytes; return false on failure.
    virtual bool decompress(std::span<const std::byte> stored, std::span<std::byte> out) = 0;
    virtual std::string name() const = 0;
};
const char* toString(ReadStatus s);

struct TableVerification {
    bool sizeFieldMatches = false;
    bool layoutMatches = false;  // table offsets follow the documented arithmetic
    bool entryTableHash = false;
    bool blockTableHash = false;
    bool symbolTableHash = false;  // true when the table is absent
    bool ok() const {
        return sizeFieldMatches && layoutMatches && entryTableHash && blockTableHash &&
               symbolTableHash;
    }
};

class Package {
public:
    // Maps a generation number to the file that holds it (same package id and
    // language). Return an empty path if unknown.
    using GenerationResolver = std::function<std::filesystem::path(std::uint16_t generation)>;

    // Returns false and fills `error` on failure. The file is never modified.
    bool open(const std::filesystem::path& path, std::string& error);

    const std::filesystem::path& path() const { return path_; }
    const PackageHeader& header() const { return header_; }
    const std::vector<PackageEntry>& entries() const { return entries_; }
    const std::vector<PackageBlock>& blocks() const { return blocks_; }
    const std::vector<NamedTag>& namedTags() const { return namedTags_; }
    const TableVerification& verification() const { return verification_; }

    // Reads the stored (possibly compressed) bytes of one block and checks
    // them against the block SHA-1. Blocks owned by another generation are
    // read through `resolver`.
    ReadStatus readStoredBlock(std::uint32_t blockIndex, std::vector<std::byte>& out,
                               const GenerationResolver& resolver = {}) const;

    // Reads a block and returns its decoded bytes: the stored bytes when the
    // block is uncompressed, otherwise the output of `decompressor` (exactly
    // decodedBlockSize() bytes, retried at the full logical block size if the
    // backend rejects the computed size).
    ReadStatus readDecodedBlock(std::uint32_t blockIndex, std::vector<std::byte>& out,
                                const GenerationResolver& resolver = {},
                                BlockDecompressor* decompressor = nullptr) const;

    // Reads an entry's bytes. Without a decompressor this succeeds only when
    // every block it spans is stored uncompressed.
    ReadStatus readEntry(std::uint32_t entryIndex, std::vector<std::byte>& out,
                         const GenerationResolver& resolver = {},
                         BlockDecompressor* decompressor = nullptr) const;

    // Size a compressed block decodes to: the furthest end of any entry data
    // inside it, rounded up to kDecodedSizeQuantum, at most kLogicalBlockSize.
    // Rule as documented by D1 Reimagined (scripts/d1_pkg.py, citing
    // lizardpeter/destiny-1); independently implemented here. Blocks no entry
    // touches report kLogicalBlockSize.
    std::uint32_t decodedBlockSize(std::uint32_t blockIndex) const;

    // Cheap pre-check using the tables only: would readEntry need Oodle?
    // (True when the entry's first block is compressed; later blocks are
    // discovered while reading.)
    bool entryStartsCompressed(std::uint32_t entryIndex) const;

private:
    std::filesystem::path path_;
    PackageHeader header_;
    std::vector<PackageEntry> entries_;
    std::vector<PackageBlock> blocks_;
    std::vector<NamedTag> namedTags_;
    std::vector<std::uint32_t> blockDataEnd_;  // furthest entry end per block (0 = unused)
    TableVerification verification_;
};

}  // namespace pb::assets
