// Platinum Banner - Destiny language string tables (read-only decoder).
//
// Layout facts (little-endian) are from D1 Reimagined's tools/ps4_setup/d1-scenarios.py
// (GPL-2.0-or-later, read as documentation; this is an independent implementation), checked here
// against the supplied build 56578 data by decoding real tables:
//   u64 selfSize at +0
//   array field at +0x08 -> 0x20-byte parts  {i64 formatRel, i64 textRel (from +8), u32 ?,
//                                             u16 byteLength at +0x14, u16 charCount, u16 shift}
//   array field at +0x48 -> 0x10-byte strings {i64 relToFirstPart, u64 partCount}
// An array field is {u64 count, i64 rel}; the array header sits at field+8+rel and is
// {u64 count, ...} preceded by the u32 marker 0x80800184; elements start 0x10 after the header.
// Text bytes are stored minus `shift` (mod 256) and are UTF-8 once shifted back.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace pb::assets {

struct StringPart {
    std::string text;          // decoded UTF-8 bytes
    std::uint16_t shift = 0;
    std::uint16_t charCount = 0;
    std::int64_t formatRel = 0;  // non-zero: the part carries a formatting descriptor
    std::uint32_t unknown10 = 0; // u32 at +0x10, meaning not decoded
};

struct StringTable {
    std::vector<StringPart> parts;
    struct Entry {
        std::uint32_t firstPart = 0;
        std::uint32_t partCount = 0;
    };
    std::vector<Entry> strings;

    std::string text(std::size_t stringIndex) const;
};

// Returns nullopt unless `data` has exactly the documented shape (sizes, markers, bounds).
std::optional<StringTable> parseStringTable(std::span<const std::byte> data);

}  // namespace pb::assets
