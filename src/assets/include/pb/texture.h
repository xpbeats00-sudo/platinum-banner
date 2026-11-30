// Platinum Banner - Destiny PS4 Texture2D decoding (independent implementation).
//
// Facts used (lizardpeter/destiny-1 spec/D1_GPU_RESOURCES.md and D1_RESOURCE_CLASSES.md, read as
// documentation; that repository has no licence, so no code was taken from it), each checked
// against the supplied build 56578 data by `platinum_banner --textures`:
//   * a Texture2D header is entry class 32:1, 0x3C bytes: u32 data size at +0x00, u16 at +0x06
//     whose bits 4..9 are the GCN surface data format, u32 0xBEEFCAFE at +0x24, u16 width,
//     height, depth and array size at +0x28..+0x2F;
//   * the entry record's first word is a reference (tag) to another entry: from a 32:1 header to
//     its pixel data (class 1:1), or to a 65:1 entry whose own reference is the 5:1 pixel data;
//   * PS4 pixel data is tiled: 8 x 8 groups of format blocks in Morton order, dimensions padded
//     to powers of two.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace pb::assets {

inline constexpr std::uint32_t kTextureMagic = 0xBEEFCAFE;
inline constexpr std::size_t kPs4TextureHeaderSize = 0x3C;

// GCN surface data formats (AMD "DATA_FORMAT" enumeration) that matter here.
enum class GcnFormat : std::uint8_t {
    Fmt8 = 1,
    Fmt8_8 = 3,
    Fmt8_8_8_8 = 10,
    Bc1 = 35,
    Bc2 = 36,
    Bc3 = 37,
    Bc4 = 38,
    Bc5 = 39,
    Bc6 = 40,
    Bc7 = 41,
};
const char* gcnFormatName(std::uint8_t format);
// Bytes per 4x4 block for block formats, or per pixel for uncompressed ones; 0 = unsupported.
std::uint32_t gcnBytesPerElement(std::uint8_t format, bool& blockCompressed);

struct Ps4TextureHeader {
    std::uint32_t dataSize = 0;
    std::uint16_t formatWord = 0;
    std::uint8_t format = 0;  // (formatWord >> 4) & 0x3F
    std::uint16_t width = 0, height = 0, depth = 0, arraySize = 0;
    std::uint32_t flags1 = 0, flags2 = 0, flags3 = 0;
};
std::optional<Ps4TextureHeader> parsePs4TextureHeader(std::span<const std::byte> data);

// Untiles one mip level (the first, at the start of `tiled`) into linear block order. Returns
// empty when `tiled` is too small for the padded surface.
std::vector<std::byte> untilePs4(std::span<const std::byte> tiled, std::uint32_t width, std::uint32_t height,
                                 std::uint8_t format);

// Decodes linear BC1/BC3/BC4/BC5 or 8_8_8_8 data to RGBA8 (top row first). BC4 is shown as grey;
// BC5 as a normal map (R, G, reconstructed B). Empty for an unsupported format.
std::vector<std::uint8_t> decodeToRgba(std::span<const std::byte> linear, std::uint32_t width, std::uint32_t height,
                                       std::uint8_t format);

}  // namespace pb::assets
