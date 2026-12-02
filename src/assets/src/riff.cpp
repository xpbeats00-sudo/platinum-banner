#include "pb/riff.h"

#include <cstring>
#include <format>

namespace pb::assets {
namespace {

std::uint32_t rd32(std::span<const std::byte> b, std::size_t o) {
    return static_cast<std::uint32_t>(b[o]) | (static_cast<std::uint32_t>(b[o + 1]) << 8) |
           (static_cast<std::uint32_t>(b[o + 2]) << 16) | (static_cast<std::uint32_t>(b[o + 3]) << 24);
}
std::uint16_t rd16(std::span<const std::byte> b, std::size_t o) {
    return static_cast<std::uint16_t>(static_cast<unsigned>(b[o]) | (static_cast<unsigned>(b[o + 1]) << 8));
}
bool tagIs(std::span<const std::byte> b, std::size_t o, const char* tag) {
    return std::memcmp(b.data() + o, tag, 4) == 0;
}

}  // namespace

std::optional<WaveInfo> parseWave(std::span<const std::byte> b) {
    if (b.size() < 12 || !tagIs(b, 0, "RIFF") || !tagIs(b, 8, "WAVE")) return std::nullopt;
    WaveInfo w;
    w.riffSize = rd32(b, 4);
    w.sizeConsistent = static_cast<std::uint64_t>(w.riffSize) + 8 == b.size();

    std::size_t off = 12;
    while (off + 8 <= b.size() && w.chunks.size() < 256) {
        RiffChunk c;
        for (std::size_t k = 0; k < 4; ++k) {
            const auto ch = static_cast<char>(b[off + k]);
            c.id.push_back(ch >= 0x20 && ch < 0x7F ? ch : '?');
        }
        c.offset = static_cast<std::uint32_t>(off);
        c.size = rd32(b, off + 4);
        w.chunks.push_back(c);
        const std::size_t payload = off + 8;
        if (c.id == "fmt " && c.size >= 16 && payload + 16 <= b.size()) {
            w.hasFmt = true;
            w.fmtSize = c.size;
            w.formatTag = rd16(b, payload);
            w.channels = rd16(b, payload + 2);
            w.sampleRate = rd32(b, payload + 4);
            w.avgBytesPerSecond = rd32(b, payload + 8);
            w.blockAlign = rd16(b, payload + 12);
            w.bitsPerSample = rd16(b, payload + 14);
        } else if (c.id == "data") {
            w.hasData = true;
            w.dataSize = c.size;
        }
        // Chunks are padded to even sizes.
        const std::uint64_t next = static_cast<std::uint64_t>(payload) + c.size + (c.size & 1u);
        if (next <= off || next > b.size()) break;
        off = static_cast<std::size_t>(next);
    }
    return w;
}

std::string formatTagName(std::uint16_t tag) {
    switch (tag) {
        case 0x0001: return "PCM";
        case 0x0002: return "MS ADPCM";
        case 0x0003: return "IEEE float";
        case 0xFFFE: return "extensible";
        default: return std::format("0x{:04X}", tag);
    }
}

}  // namespace pb::assets
