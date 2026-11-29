#include "pb/package_header.h"

#include <charconv>
#include <cstring>
#include <utility>
#include <vector>

namespace pb::assets {
namespace {

std::uint16_t rd16(std::span<const std::byte> b, std::size_t off) {
    return static_cast<std::uint16_t>(static_cast<unsigned>(b[off]) |
                                      (static_cast<unsigned>(b[off + 1]) << 8));
}

std::uint32_t rd32(std::span<const std::byte> b, std::size_t off) {
    return static_cast<std::uint32_t>(rd16(b, off)) |
           (static_cast<std::uint32_t>(rd16(b, off + 2)) << 16);
}

bool parseHex4(std::string_view s, std::uint16_t& out) {
    if (s.size() != 4) return false;
    unsigned v = 0;
    const auto r = std::from_chars(s.data(), s.data() + s.size(), v, 16);
    if (r.ec != std::errc{} || r.ptr != s.data() + s.size()) return false;
    out = static_cast<std::uint16_t>(v);
    return true;
}

bool parseDec(std::string_view s, std::uint16_t& out) {
    if (s.empty() || s.size() > 5) return false;
    unsigned v = 0;
    const auto r = std::from_chars(s.data(), s.data() + s.size(), v, 10);
    if (r.ec != std::errc{} || r.ptr != s.data() + s.size() || v > 0xFFFF) return false;
    out = static_cast<std::uint16_t>(v);
    return true;
}

}  // namespace

std::optional<PackageHeader> parsePackageHeader(std::span<const std::byte> bytes) {
    if (bytes.size() < kPackageHeaderSize) return std::nullopt;

    const auto table = [&](std::size_t off) {
        TableRef t;
        t.count = rd32(bytes, off);
        t.offset = rd32(bytes, off + 4);
        for (std::size_t i = 0; i < t.sha1.size(); ++i) {
            t.sha1[i] = static_cast<std::uint8_t>(bytes[off + 8 + i]);
        }
        return t;
    };

    PackageHeader h;
    h.magic = rd16(bytes, 0x00);
    h.formatVersion = rd16(bytes, 0x02);
    h.packageId = rd16(bytes, 0x04);
    h.typeFlag = rd16(bytes, 0x06);
    h.guid = static_cast<std::uint64_t>(rd32(bytes, 0x08)) |
             (static_cast<std::uint64_t>(rd32(bytes, 0x0c)) << 32);
    h.buildTime = rd32(bytes, 0x10);
    h.buildId = rd32(bytes, 0x18);
    h.contentRevision = rd32(bytes, 0x1c);
    h.patchId = rd16(bytes, 0x20);
    h.languageId = rd16(bytes, 0x22);
    for (std::size_t i = 0x24; i < 0xA4; ++i) {
        const char c = static_cast<char>(bytes[i]);
        if (c == '\0') break;
        if (c < 0x20 || c > 0x7E) return std::nullopt;
        h.buildString.push_back(c);
    }
    h.unknownA4 = rd32(bytes, 0xa4);
    h.unknownA8 = rd32(bytes, 0xa8);
    h.signatureOffset = rd32(bytes, 0xb0);
    h.entries = table(0xb4);
    h.blocks = table(0xd0);
    h.symbols = table(0xec);
    h.totalSize = rd32(bytes, 0x13c);
    return h;
}

std::uint16_t languageIdForSuffix(std::string_view suffix) {
    struct Entry {
        std::string_view name;
        std::uint16_t id;
    };
    constexpr Entry kLanguages[] = {
        {"en", 1}, {"fr", 2}, {"it", 3}, {"de", 4}, {"sp", 5}, {"jpn", 6}, {"pt", 7},
    };
    for (const Entry& e : kLanguages) {
        if (suffix == e.name) return e.id;
    }
    return 0;
}

std::optional<PackageFileName> parsePackageFileName(const std::string& fileName) {
    constexpr std::string_view ext = ".pkg";
    std::string_view s = fileName;
    if (s.size() <= ext.size() || s.substr(s.size() - ext.size()) != ext) return std::nullopt;
    s.remove_suffix(ext.size());

    std::vector<std::string_view> parts;
    for (std::size_t start = 0;;) {
        const std::size_t us = s.find('_', start);
        parts.push_back(s.substr(start, us == std::string_view::npos ? us : us - start));
        if (us == std::string_view::npos) break;
        start = us + 1;
    }
    // Minimum: platform, name, id, patch.
    if (parts.size() < 4) return std::nullopt;

    PackageFileName out;
    if (!parseDec(parts.back(), out.patchId)) return std::nullopt;

    // nameEnd = index one past the last name part.
    std::size_t nameEnd = parts.size() - 2;
    const std::string_view tag = parts[nameEnd];
    if (parseHex4(tag, out.packageId)) {
        out.hasPackageId = true;
    } else if (languageIdForSuffix(tag) != 0) {
        if (parts.size() < 5) return std::nullopt;
        out.language = std::string(tag);
        --nameEnd;
        if (!parseHex4(parts[nameEnd], out.packageId)) return std::nullopt;
        out.hasPackageId = true;
    } else if (tag == "unpatchable" || tag == "unp3" || tag == "unp4") {
        out.variant = std::string(tag);
    } else {
        return std::nullopt;
    }
    if (nameEnd < 2) return std::nullopt;
    const std::size_t idIndex = nameEnd;

    out.platform = std::string(parts[0]);
    for (std::size_t i = 1; i < idIndex; ++i) {
        if (i > 1) out.name.push_back('_');
        out.name.append(parts[i]);
    }
    return out;
}

}  // namespace pb::assets
