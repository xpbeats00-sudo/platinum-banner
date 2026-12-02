#include "pb/string_table.h"

#include <cstring>

namespace pb::assets {
namespace {

constexpr std::uint32_t kArrayMarker = 0x80800184;

template <class T>
bool read(std::span<const std::byte> d, std::size_t off, T& out) {
    if (off > d.size() || d.size() - off < sizeof(T)) return false;
    std::memcpy(&out, d.data() + off, sizeof(T));
    return true;
}

// Resolves the array field at `field`; returns the offset of element 0.
bool arrayAt(std::span<const std::byte> d, std::size_t field, std::size_t stride, std::uint64_t& count,
             std::size_t& first) {
    std::uint64_t n = 0, headCount = 0;
    std::int64_t rel = 0;
    std::uint32_t marker = 0;
    if (!read(d, field, n) || !read(d, field + 8, rel)) return false;
    const std::int64_t head = static_cast<std::int64_t>(field) + 8 + rel;
    if (head < 4 || static_cast<std::uint64_t>(head) + 16 > d.size()) return false;
    if (!read(d, static_cast<std::size_t>(head) - 4, marker) || marker != kArrayMarker) return false;
    if (!read(d, static_cast<std::size_t>(head), headCount) || headCount != n) return false;
    first = static_cast<std::size_t>(head) + 16;
    if (n > (d.size() - first) / stride) return false;
    count = n;
    return true;
}

}  // namespace

std::string StringTable::text(std::size_t i) const {
    std::string out;
    if (i >= strings.size()) return out;
    const Entry& e = strings[i];
    for (std::uint32_t p = 0; p < e.partCount; ++p) out += parts[e.firstPart + p].text;
    return out;
}

std::optional<StringTable> parseStringTable(std::span<const std::byte> d) {
    std::uint64_t self = 0;
    if (d.size() < 0x58 || !read(d, 0, self) || self != d.size()) return std::nullopt;
    std::uint64_t partCount = 0, stringCount = 0;
    std::size_t partsAt = 0, stringsAt = 0;
    if (!arrayAt(d, 0x08, 0x20, partCount, partsAt) || !arrayAt(d, 0x48, 0x10, stringCount, stringsAt)) {
        return std::nullopt;
    }
    if (partCount == 0 || partCount > 1'000'000 || stringCount > 1'000'000) return std::nullopt;

    StringTable t;
    t.parts.resize(static_cast<std::size_t>(partCount));
    for (std::size_t i = 0; i < t.parts.size(); ++i) {
        const std::size_t b = partsAt + i * 0x20;
        std::int64_t textRel = 0;
        std::uint16_t bytes = 0;
        StringPart& p = t.parts[i];
        read(d, b, p.formatRel);
        read(d, b + 8, textRel);
        read(d, b + 0x10, p.unknown10);
        read(d, b + 0x14, bytes);
        read(d, b + 0x16, p.charCount);
        read(d, b + 0x18, p.shift);
        const std::int64_t at = static_cast<std::int64_t>(b) + 8 + textRel;
        if (at < 0 || static_cast<std::uint64_t>(at) + bytes > d.size()) return std::nullopt;
        p.text.resize(bytes);
        for (std::size_t k = 0; k < bytes; ++k) {
            p.text[k] = static_cast<char>((static_cast<unsigned>(d[static_cast<std::size_t>(at) + k]) + p.shift) & 0xFF);
        }
    }
    t.strings.resize(static_cast<std::size_t>(stringCount));
    for (std::size_t i = 0; i < t.strings.size(); ++i) {
        const std::size_t e = stringsAt + i * 0x10;
        std::int64_t rel = 0;
        std::uint64_t n = 0;
        read(d, e, rel);
        read(d, e + 8, n);
        if (n == 0) continue;
        const std::int64_t first = static_cast<std::int64_t>(e) + rel - static_cast<std::int64_t>(partsAt);
        if (first < 0 || first % 0x20 != 0) return std::nullopt;
        const std::uint64_t index = static_cast<std::uint64_t>(first) / 0x20;
        if (index + n > partCount) return std::nullopt;
        t.strings[i] = {static_cast<std::uint32_t>(index), static_cast<std::uint32_t>(n)};
    }
    return t;
}

}  // namespace pb::assets
