#include "pb/package.h"

#include <array>
#include <fstream>

namespace pb::assets {
namespace {

std::uint32_t rd32(const std::byte* p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}
std::uint16_t rd16(const std::byte* p) {
    return static_cast<std::uint16_t>(static_cast<unsigned>(p[0]) |
                                      (static_cast<unsigned>(p[1]) << 8));
}

constexpr std::uint64_t roundUp800(std::uint64_t x) { return (x + 0x7FFu) & ~std::uint64_t{0x7FF}; }

bool readAt(std::ifstream& in, std::uint64_t offset, std::size_t size, std::vector<std::byte>& out) {
    out.resize(size);
    if (size == 0) return true;
    in.clear();
    in.seekg(static_cast<std::streamoff>(offset));
    in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(size));
    return static_cast<std::size_t>(in.gcount()) == size;
}

}  // namespace

const char* toString(ReadStatus s) {
    switch (s) {
        case ReadStatus::Ok: return "ok";
        case ReadStatus::NoData: return "no data in this package";
        case ReadStatus::OutOfRange: return "index or offset out of range";
        case ReadStatus::CompressedBlock: return "compressed block and no decompressor supplied";
        case ReadStatus::GenerationMissing: return "owning generation file not found";
        case ReadStatus::HashMismatch: return "block SHA-1 mismatch";
        case ReadStatus::IoError: return "I/O error";
        case ReadStatus::DecompressFailed: return "decompressor rejected the block";
    }
    return "?";
}

ResourceClassInfo describeResourceClass(std::uint8_t type, std::uint8_t subtype) {
    struct Row {
        std::uint8_t type, subtype;
        const char* label;
    };
    static constexpr Row kRows[] = {
        {16, 0, "structured tag"},
        {32, 1, "Texture2D header"},
        {65, 1, "texture intermediate"},
        {5, 1, "texture terminal payload"},
        {1, 1, "Texture2D data"},
        {32, 2, "TextureCube header"},
        {1, 2, "TextureCube data"},
        {32, 3, "Texture3D header"},
        {32, 4, "VertexBuffer header"},
        {1, 4, "VertexBuffer data"},
        {32, 6, "IndexBuffer header"},
        {1, 6, "IndexBuffer data"},
        {32, 7, "GPU subtype 7 header (likely constant buffer)"},
        {1, 7, "GPU subtype 7 data"},
        {32, 8, "PixelShader header"},
        {1, 8, "PixelShader data"},
        {32, 9, "VertexShader header"},
        {32, 16, "TextureSampler header"},
        {1, 16, "TextureSampler data"},
        {128, 0, "global tag"},
        {0, 19, "Wwise init bank"},
        {0, 20, "Wwise bank"},
        {8, 21, "Wwise stream"},
        // Not in the lizardpeter map; readable samples here begin with "CRID"
        // (CRI movie container), matching the Sunrise documentation.
        {8, 0, "movie (CRI USM)"},
    };
    for (const Row& r : kRows) {
        if (r.type == type && r.subtype == subtype) return {r.label};
    }
    return {};
}

bool Package::open(const std::filesystem::path& path, std::string& error) {
    path_ = path;
    entries_.clear();
    blocks_.clear();
    namedTags_.clear();
    blockDataEnd_.clear();
    verification_ = {};

    std::error_code ec;
    const std::uintmax_t fileSize = std::filesystem::file_size(path, ec);
    if (ec) {
        error = "cannot stat file";
        return false;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "cannot open file";
        return false;
    }

    std::vector<std::byte> buf;
    if (!readAt(in, 0, kPackageHeaderSize, buf)) {
        error = "file shorter than a package header";
        return false;
    }
    const auto header = parsePackageHeader(buf);
    if (!header || !header->isD1Ps4()) {
        error = "not a Destiny 1 PS4 package (magic/version mismatch)";
        return false;
    }
    header_ = *header;

    const std::uint64_t entryBytes = std::uint64_t{header_.entries.count} * kEntryRecordSize;
    const std::uint64_t blockBytes = std::uint64_t{header_.blocks.count} * kBlockRecordSize;
    const std::uint64_t symbolBytes = std::uint64_t{header_.symbols.count} * kSymbolRecordSize;
    if (header_.entries.count == 0 || header_.entries.count > kMaxEntries ||
        header_.entries.offset + entryBytes > fileSize ||
        header_.blocks.offset + blockBytes > fileSize ||
        (header_.symbols.count != 0 && header_.symbols.offset + symbolBytes > fileSize)) {
        error = "table descriptors point outside the file";
        return false;
    }

    verification_.sizeFieldMatches = header_.totalSize == fileSize;
    verification_.layoutMatches =
        header_.entries.offset == 0x1000 + roundUp800(symbolBytes) &&
        header_.blocks.offset == header_.entries.offset + roundUp800(entryBytes);

    // Entry table.
    if (!readAt(in, header_.entries.offset, static_cast<std::size_t>(entryBytes), buf)) {
        error = "truncated entry table";
        return false;
    }
    verification_.entryTableHash = sha1(buf) == header_.entries.sha1;
    entries_.resize(header_.entries.count);
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        const std::byte* p = buf.data() + i * kEntryRecordSize;
        const std::uint64_t loc = static_cast<std::uint64_t>(rd32(p + 8)) |
                                  (static_cast<std::uint64_t>(rd32(p + 12)) << 32);
        PackageEntry& e = entries_[i];
        e.classTag = rd32(p);
        e.unknown04 = rd32(p + 4);
        e.blockIndex = static_cast<std::uint32_t>(loc & 0x3FFFu);
        e.offsetInBlock = static_cast<std::uint32_t>((loc >> 14) & 0x3FFFu) * 16u;
        e.size = static_cast<std::uint32_t>((loc >> 28) & 0x3FFFFFFFu);
    }

    // Block table.
    if (!readAt(in, header_.blocks.offset, static_cast<std::size_t>(blockBytes), buf)) {
        error = "truncated block table";
        return false;
    }
    verification_.blockTableHash = sha1(buf) == header_.blocks.sha1;
    blocks_.resize(header_.blocks.count);
    for (std::size_t i = 0; i < blocks_.size(); ++i) {
        const std::byte* p = buf.data() + i * kBlockRecordSize;
        PackageBlock& b = blocks_[i];
        b.fileOffset = rd32(p);
        b.storedSize = rd32(p + 4);
        b.generation = rd16(p + 8);
        b.flags = rd16(p + 10);
        for (std::size_t k = 0; k < b.sha1.size(); ++k) {
            b.sha1[k] = static_cast<std::uint8_t>(p[12 + k]);
        }
    }

    // Furthest entry end inside each block, for decodedBlockSize().
    blockDataEnd_.assign(blocks_.size(), 0);
    for (const PackageEntry& en : entries_) {
        if (en.size == 0) continue;
        const std::uint64_t startPos = std::uint64_t{en.blockIndex} * kLogicalBlockSize + en.offsetInBlock;
        const std::uint64_t endPos = startPos + en.size;
        const std::uint64_t lastBlock = (endPos - 1) / kLogicalBlockSize;
        for (std::uint64_t bi = en.blockIndex; bi <= lastBlock && bi < blocks_.size(); ++bi) {
            const std::uint64_t within = endPos - bi * kLogicalBlockSize;
            const auto clamped = static_cast<std::uint32_t>(within < kLogicalBlockSize ? within : kLogicalBlockSize);
            if (clamped > blockDataEnd_[bi]) blockDataEnd_[bi] = clamped;
        }
    }

    // Symbol table: only its integrity is checked; records are not decoded.
    if (header_.symbols.count == 0) {
        verification_.symbolTableHash = true;
    } else if (readAt(in, header_.symbols.offset, static_cast<std::size_t>(symbolBytes), buf)) {
        verification_.symbolTableHash = sha1(buf) == header_.symbols.sha1;
        namedTags_.resize(header_.symbols.count);
        for (std::size_t i = 0; i < namedTags_.size(); ++i) {
            const std::byte* p = buf.data() + i * kSymbolRecordSize;
            NamedTag& t = namedTags_[i];
            t.tag = rd32(p);
            t.classTag = rd32(p + 4);
            for (std::size_t k = 8; k < kSymbolRecordSize; ++k) {
                const char c = static_cast<char>(p[k]);
                if (c == 0) break;
                // Keep output printable whatever the file contains.
                t.name.push_back(c >= 0x20 && c < 0x7F ? c : '?');
            }
        }
    }
    return true;
}

ReadStatus Package::readStoredBlock(std::uint32_t blockIndex, std::vector<std::byte>& out,
                                    const GenerationResolver& resolver) const {
    out.clear();
    if (blockIndex >= blocks_.size()) return ReadStatus::OutOfRange;
    const PackageBlock& b = blocks_[blockIndex];
    if (b.storedSize > kLogicalBlockSize) return ReadStatus::OutOfRange;

    std::filesystem::path source = path_;
    if (b.generation != header_.patchId) {
        if (!resolver) return ReadStatus::GenerationMissing;
        source = resolver(b.generation);
        if (source.empty()) return ReadStatus::GenerationMissing;
    }
    std::ifstream in(source, std::ios::binary);
    if (!in) return ReadStatus::IoError;
    if (!readAt(in, b.fileOffset, b.storedSize, out)) return ReadStatus::OutOfRange;
    if (sha1(out) != b.sha1) return ReadStatus::HashMismatch;
    return ReadStatus::Ok;
}

bool Package::entryStartsCompressed(std::uint32_t entryIndex) const {
    if (entryIndex >= entries_.size()) return false;
    const PackageEntry& e = entries_[entryIndex];
    return e.size != 0 && e.blockIndex < blocks_.size() && blocks_[e.blockIndex].compressed();
}

std::uint32_t Package::decodedBlockSize(std::uint32_t blockIndex) const {
    if (blockIndex >= blockDataEnd_.size() || blockDataEnd_[blockIndex] == 0) return kLogicalBlockSize;
    const std::uint32_t end = blockDataEnd_[blockIndex];
    const std::uint32_t rounded = (end + kDecodedSizeQuantum - 1) / kDecodedSizeQuantum * kDecodedSizeQuantum;
    return rounded < kLogicalBlockSize ? rounded : kLogicalBlockSize;
}

ReadStatus Package::readDecodedBlock(std::uint32_t blockIndex, std::vector<std::byte>& out,
                                     const GenerationResolver& resolver,
                                     BlockDecompressor* decompressor) const {
    out.clear();
    if (blockIndex >= blocks_.size()) return ReadStatus::OutOfRange;
    if (blocks_[blockIndex].compressed() && !decompressor) return ReadStatus::CompressedBlock;
    std::vector<std::byte> stored;
    const ReadStatus st = readStoredBlock(blockIndex, stored, resolver);
    if (st != ReadStatus::Ok) return st;
    if (!blocks_[blockIndex].compressed()) {
        out = std::move(stored);
        return ReadStatus::Ok;
    }
    const std::uint32_t size = decodedBlockSize(blockIndex);
    out.resize(size);
    if (decompressor->decompress(stored, out)) return ReadStatus::Ok;
    if (size != kLogicalBlockSize) {
        // The sizing rule is upstream's; fall back to a full block in case it
        // does not hold for some block.
        out.assign(kLogicalBlockSize, std::byte{0});
        if (decompressor->decompress(stored, out)) return ReadStatus::Ok;
    }
    out.clear();
    return ReadStatus::DecompressFailed;
}

ReadStatus Package::readEntry(std::uint32_t entryIndex, std::vector<std::byte>& out,
                              const GenerationResolver& resolver,
                              BlockDecompressor* decompressor) const {
    out.clear();
    if (entryIndex >= entries_.size()) return ReadStatus::OutOfRange;
    const PackageEntry& e = entries_[entryIndex];
    if (e.size == 0) return ReadStatus::NoData;

    // Concatenate consecutive blocks until offset + size bytes are available.
    // Entries address blocks in logical kLogicalBlockSize units, so a decoded
    // block shorter than that is padded before the next one is appended.
    const std::uint64_t needed = std::uint64_t{e.offsetInBlock} + e.size;
    std::vector<std::byte> plain;
    std::vector<std::byte> block;
    for (std::uint32_t bi = e.blockIndex; plain.size() < needed; ++bi) {
        if (bi >= blocks_.size()) return ReadStatus::OutOfRange;
        const ReadStatus st = readDecodedBlock(bi, block, resolver, decompressor);
        if (st != ReadStatus::Ok) return st;
        if (block.empty()) return ReadStatus::OutOfRange;
        if (blocks_[bi].compressed() && block.size() < kLogicalBlockSize) {
            block.resize(kLogicalBlockSize, std::byte{0});
        }
        plain.insert(plain.end(), block.begin(), block.end());
    }
    out.assign(plain.begin() + e.offsetInBlock, plain.begin() + static_cast<std::ptrdiff_t>(needed));
    return ReadStatus::Ok;
}

}  // namespace pb::assets
