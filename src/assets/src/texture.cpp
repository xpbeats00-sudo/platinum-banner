#include "pb/texture.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace pb::assets {
namespace {

template <class T>
T rd(std::span<const std::byte> d, std::size_t off) {
    T v{};
    std::memcpy(&v, d.data() + off, sizeof(T));
    return v;
}

std::uint32_t nextPow2(std::uint32_t v) {
    std::uint32_t p = 1;
    while (p < v) p <<= 1;
    return p;
}

// Morton index of (x, y) inside an 8 x 8 group: x in the even bits, y in the odd bits.
std::uint32_t morton8(std::uint32_t x, std::uint32_t y) {
    std::uint32_t m = 0;
    for (int b = 0; b < 3; ++b) {
        m |= ((x >> b) & 1u) << (2 * b);
        m |= ((y >> b) & 1u) << (2 * b + 1);
    }
    return m;
}

struct Rgb {
    std::uint8_t r, g, b;
};
Rgb unpack565(std::uint16_t c) {
    const std::uint8_t r = static_cast<std::uint8_t>((c >> 11) & 31), g = static_cast<std::uint8_t>((c >> 5) & 63),
                       b = static_cast<std::uint8_t>(c & 31);
    return {static_cast<std::uint8_t>((r << 3) | (r >> 2)), static_cast<std::uint8_t>((g << 2) | (g >> 4)),
            static_cast<std::uint8_t>((b << 3) | (b >> 2))};
}

// Colour block (8 bytes) into 16 RGBA texels. `forceFour` = BC2/BC3 colour (always 4 colours).
void colourBlock(const std::uint8_t* p, std::array<std::uint8_t, 64>& out, bool forceFour) {
    const std::uint16_t c0 = static_cast<std::uint16_t>(p[0] | (p[1] << 8)), c1 = static_cast<std::uint16_t>(p[2] | (p[3] << 8));
    const Rgb a = unpack565(c0), b = unpack565(c1);
    std::array<std::array<std::uint8_t, 4>, 4> pal{};
    pal[0] = {a.r, a.g, a.b, 255};
    pal[1] = {b.r, b.g, b.b, 255};
    if (forceFour || c0 > c1) {
        pal[2] = {static_cast<std::uint8_t>((2 * a.r + b.r) / 3), static_cast<std::uint8_t>((2 * a.g + b.g) / 3),
                  static_cast<std::uint8_t>((2 * a.b + b.b) / 3), 255};
        pal[3] = {static_cast<std::uint8_t>((a.r + 2 * b.r) / 3), static_cast<std::uint8_t>((a.g + 2 * b.g) / 3),
                  static_cast<std::uint8_t>((a.b + 2 * b.b) / 3), 255};
    } else {
        pal[2] = {static_cast<std::uint8_t>((a.r + b.r) / 2), static_cast<std::uint8_t>((a.g + b.g) / 2),
                  static_cast<std::uint8_t>((a.b + b.b) / 2), 255};
        pal[3] = {0, 0, 0, 0};
    }
    const std::uint32_t bits = static_cast<std::uint32_t>(p[4] | (p[5] << 8) | (p[6] << 16) | (p[7] << 24));
    for (int i = 0; i < 16; ++i) {
        const auto& c = pal[(bits >> (2 * i)) & 3];
        std::memcpy(&out[static_cast<std::size_t>(i) * 4], c.data(), 4);
    }
}

// BC4-style single channel block (8 bytes) into 16 values.
void channelBlock(const std::uint8_t* p, std::array<std::uint8_t, 16>& out) {
    const int a0 = p[0], a1 = p[1];
    std::array<int, 8> v{a0, a1};
    if (a0 > a1) {
        for (int i = 1; i < 7; ++i) v[static_cast<std::size_t>(i) + 1] = ((7 - i) * a0 + i * a1) / 7;
    } else {
        for (int i = 1; i < 5; ++i) v[static_cast<std::size_t>(i) + 1] = ((5 - i) * a0 + i * a1) / 5;
        v[6] = 0;
        v[7] = 255;
    }
    std::uint64_t bits = 0;
    for (int i = 0; i < 6; ++i) bits |= static_cast<std::uint64_t>(p[2 + i]) << (8 * i);
    for (int i = 0; i < 16; ++i) out[static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(v[(bits >> (3 * i)) & 7]);
}

}  // namespace

const char* gcnFormatName(std::uint8_t f) {
    switch (static_cast<GcnFormat>(f)) {
        case GcnFormat::Fmt8: return "8";
        case GcnFormat::Fmt8_8: return "8_8";
        case GcnFormat::Fmt8_8_8_8: return "8_8_8_8";
        case GcnFormat::Bc1: return "BC1";
        case GcnFormat::Bc2: return "BC2";
        case GcnFormat::Bc3: return "BC3";
        case GcnFormat::Bc4: return "BC4";
        case GcnFormat::Bc5: return "BC5";
        case GcnFormat::Bc6: return "BC6";
        case GcnFormat::Bc7: return "BC7";
    }
    return "?";
}

std::uint32_t gcnBytesPerElement(std::uint8_t f, bool& block) {
    block = true;
    switch (static_cast<GcnFormat>(f)) {
        case GcnFormat::Bc1:
        case GcnFormat::Bc4: return 8;
        case GcnFormat::Bc2:
        case GcnFormat::Bc3:
        case GcnFormat::Bc5:
        case GcnFormat::Bc6:
        case GcnFormat::Bc7: return 16;
        default: break;
    }
    block = false;
    switch (static_cast<GcnFormat>(f)) {
        case GcnFormat::Fmt8: return 1;
        case GcnFormat::Fmt8_8: return 2;
        case GcnFormat::Fmt8_8_8_8: return 4;
        default: return 0;
    }
}

std::optional<Ps4TextureHeader> parsePs4TextureHeader(std::span<const std::byte> d) {
    if (d.size() < kPs4TextureHeaderSize || rd<std::uint32_t>(d, 0x24) != kTextureMagic) return std::nullopt;
    Ps4TextureHeader h;
    h.dataSize = rd<std::uint32_t>(d, 0x00);
    h.formatWord = rd<std::uint16_t>(d, 0x06);
    h.format = static_cast<std::uint8_t>((h.formatWord >> 4) & 0x3F);
    h.width = rd<std::uint16_t>(d, 0x28);
    h.height = rd<std::uint16_t>(d, 0x2A);
    h.depth = rd<std::uint16_t>(d, 0x2C);
    h.arraySize = rd<std::uint16_t>(d, 0x2E);
    h.flags1 = rd<std::uint32_t>(d, 0x30);
    h.flags2 = rd<std::uint32_t>(d, 0x34);
    h.flags3 = rd<std::uint32_t>(d, 0x38);
    if (h.width == 0 || h.height == 0 || h.width > 16384 || h.height > 16384) return std::nullopt;
    return h;
}

std::vector<std::byte> untilePs4(std::span<const std::byte> tiled, std::uint32_t width, std::uint32_t height,
                                 std::uint8_t format) {
    bool block = false;
    const std::uint32_t bpe = gcnBytesPerElement(format, block);
    if (bpe == 0) return {};
    const std::uint32_t ew = block ? (width + 3) / 4 : width, eh = block ? (height + 3) / 4 : height;
    // Padded to powers of two and to whole 8 x 8 groups.
    const std::uint32_t pw = std::max<std::uint32_t>(8, nextPow2(ew)), ph = std::max<std::uint32_t>(8, nextPow2(eh));
    if (tiled.size() < static_cast<std::size_t>(pw) * ph * bpe) return {};
    std::vector<std::byte> out(static_cast<std::size_t>(ew) * eh * bpe);
    const std::uint32_t groupsPerRow = pw / 8;
    for (std::uint32_t y = 0; y < eh; ++y) {
        for (std::uint32_t x = 0; x < ew; ++x) {
            const std::uint32_t group = (y / 8) * groupsPerRow + (x / 8);
            const std::size_t src = (static_cast<std::size_t>(group) * 64 + morton8(x % 8, y % 8)) * bpe;
            std::memcpy(out.data() + (static_cast<std::size_t>(y) * ew + x) * bpe, tiled.data() + src, bpe);
        }
    }
    return out;
}

std::vector<std::uint8_t> decodeToRgba(std::span<const std::byte> linear, std::uint32_t width, std::uint32_t height,
                                       std::uint8_t format) {
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(width) * height * 4);
    const auto* src = reinterpret_cast<const std::uint8_t*>(linear.data());
    const auto f = static_cast<GcnFormat>(format);
    if (f == GcnFormat::Fmt8_8_8_8) {
        if (linear.size() < rgba.size()) return {};
        std::memcpy(rgba.data(), src, rgba.size());
        return rgba;
    }
    bool block = false;
    const std::uint32_t bpe = gcnBytesPerElement(format, block);
    if (!block || !(f == GcnFormat::Bc1 || f == GcnFormat::Bc3 || f == GcnFormat::Bc4 || f == GcnFormat::Bc5)) return {};
    const std::uint32_t bw = (width + 3) / 4, bh = (height + 3) / 4;
    if (linear.size() < static_cast<std::size_t>(bw) * bh * bpe) return {};
    std::array<std::uint8_t, 64> px{};
    std::array<std::uint8_t, 16> ch0{}, ch1{};
    for (std::uint32_t by = 0; by < bh; ++by) {
        for (std::uint32_t bx = 0; bx < bw; ++bx) {
            const std::uint8_t* p = src + (static_cast<std::size_t>(by) * bw + bx) * bpe;
            switch (f) {
                case GcnFormat::Bc1: colourBlock(p, px, false); break;
                case GcnFormat::Bc3:
                    channelBlock(p, ch0);
                    colourBlock(p + 8, px, true);
                    for (int i = 0; i < 16; ++i) px[static_cast<std::size_t>(i) * 4 + 3] = ch0[static_cast<std::size_t>(i)];
                    break;
                case GcnFormat::Bc4:
                    channelBlock(p, ch0);
                    for (int i = 0; i < 16; ++i) {
                        const std::uint8_t v = ch0[static_cast<std::size_t>(i)];
                        px[static_cast<std::size_t>(i) * 4 + 0] = px[static_cast<std::size_t>(i) * 4 + 1] =
                            px[static_cast<std::size_t>(i) * 4 + 2] = v;
                        px[static_cast<std::size_t>(i) * 4 + 3] = 255;
                    }
                    break;
                default:  // BC5
                    channelBlock(p, ch0);
                    channelBlock(p + 8, ch1);
                    for (int i = 0; i < 16; ++i) {
                        const float nx = ch0[static_cast<std::size_t>(i)] / 127.5f - 1.0f, ny = ch1[static_cast<std::size_t>(i)] / 127.5f - 1.0f;
                        const float nz = std::sqrt(std::max(0.0f, 1.0f - nx * nx - ny * ny));
                        px[static_cast<std::size_t>(i) * 4 + 0] = ch0[static_cast<std::size_t>(i)];
                        px[static_cast<std::size_t>(i) * 4 + 1] = ch1[static_cast<std::size_t>(i)];
                        px[static_cast<std::size_t>(i) * 4 + 2] = static_cast<std::uint8_t>((nz * 0.5f + 0.5f) * 255.0f);
                        px[static_cast<std::size_t>(i) * 4 + 3] = 255;
                    }
                    break;
            }
            for (int ty = 0; ty < 4; ++ty) {
                const std::uint32_t y = by * 4 + static_cast<std::uint32_t>(ty);
                if (y >= height) break;
                for (int tx = 0; tx < 4; ++tx) {
                    const std::uint32_t x = bx * 4 + static_cast<std::uint32_t>(tx);
                    if (x >= width) break;
                    std::memcpy(&rgba[(static_cast<std::size_t>(y) * width + x) * 4], &px[static_cast<std::size_t>(ty * 4 + tx) * 4], 4);
                }
            }
        }
    }
    return rgba;
}

}  // namespace pb::assets
