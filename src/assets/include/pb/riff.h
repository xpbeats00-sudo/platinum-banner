// Platinum Banner - RIFF/WAVE header inspection (metadata only, no decoding).
//
// Readable Wwise stream entries (class 8:21) in the supplied data are RIFF
// files. This parser reports their chunk layout and `fmt ` fields so audio can
// be catalogued before any codec is chosen. The format tag is reported raw;
// only the standard Microsoft values are named.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace pb::assets {

struct RiffChunk {
    std::string id;           // four characters, non-printables as '?'
    std::uint32_t offset = 0; // of the chunk header within the file
    std::uint32_t size = 0;   // payload size as declared
};

struct WaveInfo {
    std::uint32_t riffSize = 0;      // declared size field (file size - 8 when consistent)
    bool sizeConsistent = false;     // riffSize + 8 == byte count supplied
    std::vector<RiffChunk> chunks;
    bool hasFmt = false;
    std::uint16_t formatTag = 0;
    std::uint16_t channels = 0;
    std::uint32_t sampleRate = 0;
    std::uint32_t avgBytesPerSecond = 0;
    std::uint16_t blockAlign = 0;
    std::uint16_t bitsPerSample = 0;
    std::uint32_t fmtSize = 0;       // > 16 means codec-specific extra data follows
    bool hasData = false;
    std::uint32_t dataSize = 0;

    // Duration estimate from avgBytesPerSecond; 0 when unknown.
    double estimatedSeconds() const {
        return (hasData && avgBytesPerSecond) ? static_cast<double>(dataSize) / avgBytesPerSecond : 0.0;
    }
};

// Returns nullopt unless the bytes start with "RIFF....WAVE". Malformed or
// truncated chunks stop the walk without failing; what was read is returned.
std::optional<WaveInfo> parseWave(std::span<const std::byte> bytes);

// "PCM", "MS ADPCM", "IEEE float", "extensible" or "0xNNNN".
std::string formatTagName(std::uint16_t tag);

}  // namespace pb::assets
