// PS4 texture decoding on synthetic data (no game data in the repository).
#include <cstdint>
#include <cstring>
#include <vector>

#include "pb/texture.h"
#include "pb_test.h"

using namespace pb::assets;

namespace {
std::vector<std::byte> bytes(std::initializer_list<int> v) {
    std::vector<std::byte> out;
    for (int b : v) out.push_back(static_cast<std::byte>(b));
    return out;
}
}  // namespace

PB_TEST(texture_header_parse_requires_magic_and_reads_fields) {
    std::vector<std::byte> h(kPs4TextureHeaderSize);
    const std::uint32_t size = 32768, magic = kTextureMagic;
    const std::uint16_t word = 0x2630, w = 256, hh = 128, one = 1;
    std::memcpy(h.data() + 0x00, &size, 4);
    std::memcpy(h.data() + 0x06, &word, 2);
    std::memcpy(h.data() + 0x28, &w, 2);
    std::memcpy(h.data() + 0x2A, &hh, 2);
    std::memcpy(h.data() + 0x2C, &one, 2);
    std::memcpy(h.data() + 0x2E, &one, 2);
    PB_CHECK(!parsePs4TextureHeader(h).has_value());  // no magic yet
    std::memcpy(h.data() + 0x24, &magic, 4);
    const auto t = parsePs4TextureHeader(h);
    PB_CHECK(t.has_value());
    if (!t) return;
    PB_CHECK(t->width == 256 && t->height == 128 && t->format == 35);  // (0x2630 >> 4) & 0x3F = BC1
    PB_CHECK(std::string(gcnFormatName(t->format)) == "BC1");
    PB_CHECK(!parsePs4TextureHeader(std::span(h).first(0x30)).has_value());  // too short
}

PB_TEST(texture_untile_follows_morton_order_in_8x8_groups) {
    // 16 x 8 elements of 1 byte (format 8): two 8 x 8 groups side by side. The tiled byte at
    // position (group * 64 + morton(x, y)) holds the linear index y * 16 + x.
    constexpr std::uint32_t w = 16, h = 8;
    std::vector<std::byte> tiled(w * h);
    for (std::uint32_t y = 0; y < h; ++y) {
        for (std::uint32_t x = 0; x < w; ++x) {
            std::uint32_t m = 0;
            for (int b = 0; b < 3; ++b) m |= (((x % 8) >> b) & 1u) << (2 * b) | (((y % 8) >> b) & 1u) << (2 * b + 1);
            tiled[(x / 8) * 64 + m] = static_cast<std::byte>(y * w + x);
        }
    }
    const auto linear = untilePs4(tiled, w, h, static_cast<std::uint8_t>(GcnFormat::Fmt8));
    PB_CHECK(linear.size() == w * h);
    bool ordered = linear.size() == w * h;
    for (std::uint32_t i = 0; ordered && i < w * h; ++i) ordered = linear[i] == static_cast<std::byte>(i);
    PB_CHECK(ordered);
    PB_CHECK(untilePs4(std::span(tiled).first(10), w, h, static_cast<std::uint8_t>(GcnFormat::Fmt8)).empty());
}

PB_TEST(texture_bc_blocks_decode) {
    // BC1, both endpoints pure red (565 0xF800), all indices 0: a red 4x4.
    const auto bc1 = bytes({0x00, 0xF8, 0x00, 0xF8, 0, 0, 0, 0});
    auto px = decodeToRgba(bc1, 4, 4, static_cast<std::uint8_t>(GcnFormat::Bc1));
    PB_CHECK(px.size() == 64 && px[0] == 255 && px[1] == 0 && px[2] == 0 && px[3] == 255 && px[60] == 255);
    // BC1 three-colour mode (c0 <= c1), index 3 = transparent black.
    const auto bc1t = bytes({0x1F, 0x00, 0x00, 0xF8, 0xFF, 0xFF, 0xFF, 0xFF});
    px = decodeToRgba(bc1t, 4, 4, static_cast<std::uint8_t>(GcnFormat::Bc1));
    PB_CHECK(px.size() == 64 && px[3] == 0);
    // BC4: endpoints 200 / 100, all indices 1 (the second endpoint): grey 100.
    const auto bc4 = bytes({200, 100, 0x49, 0x92, 0x24, 0x49, 0x92, 0x24});
    px = decodeToRgba(bc4, 4, 4, static_cast<std::uint8_t>(GcnFormat::Bc4));
    PB_CHECK(px.size() == 64 && px[0] == 100 && px[1] == 100 && px[3] == 255);
    // BC3: alpha block all index 0 (alpha 77), colour block blue (0x001F).
    std::vector<std::byte> bc3 = bytes({77, 10, 0, 0, 0, 0, 0, 0, 0x1F, 0x00, 0x1F, 0x00, 0, 0, 0, 0});
    px = decodeToRgba(bc3, 4, 4, static_cast<std::uint8_t>(GcnFormat::Bc3));
    PB_CHECK(px.size() == 64 && px[2] == 255 && px[0] == 0 && px[3] == 77);
    // Unsupported format and short data give nothing.
    PB_CHECK(decodeToRgba(bc1, 4, 4, static_cast<std::uint8_t>(GcnFormat::Bc7)).empty());
    PB_CHECK(decodeToRgba(bc1, 8, 8, static_cast<std::uint8_t>(GcnFormat::Bc1)).empty());
}
