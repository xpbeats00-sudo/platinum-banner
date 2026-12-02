#include "pb/image.h"

#include <cstdlib>
#include <fstream>
#include <vector>

namespace pb {
namespace {

void put16(std::vector<std::uint8_t>& v, std::uint16_t x) {
    v.push_back(static_cast<std::uint8_t>(x & 0xFF));
    v.push_back(static_cast<std::uint8_t>(x >> 8));
}
void put32(std::vector<std::uint8_t>& v, std::uint32_t x) {
    put16(v, static_cast<std::uint16_t>(x & 0xFFFF));
    put16(v, static_cast<std::uint16_t>(x >> 16));
}

}  // namespace

bool writeBmp(const std::filesystem::path& file, std::span<const std::uint8_t> rgba, int width,
              int height) {
    if (width <= 0 || height <= 0) return false;
    const auto w = static_cast<std::size_t>(width), h = static_cast<std::size_t>(height);
    if (rgba.size() != w * h * 4) return false;

    const std::size_t rowBytes = (w * 3 + 3) & ~static_cast<std::size_t>(3);
    const std::size_t dataBytes = rowBytes * h;

    std::vector<std::uint8_t> out;
    out.reserve(54 + dataBytes);
    out.push_back('B');
    out.push_back('M');
    put32(out, static_cast<std::uint32_t>(54 + dataBytes));
    put32(out, 0);
    put32(out, 54);
    put32(out, 40);  // BITMAPINFOHEADER
    put32(out, static_cast<std::uint32_t>(width));
    put32(out, static_cast<std::uint32_t>(-height));  // negative = top-down
    put16(out, 1);
    put16(out, 24);
    put32(out, 0);  // BI_RGB
    put32(out, static_cast<std::uint32_t>(dataBytes));
    put32(out, 2835);
    put32(out, 2835);
    put32(out, 0);
    put32(out, 0);

    for (std::size_t y = 0; y < h; ++y) {
        const std::uint8_t* row = rgba.data() + y * w * 4;
        for (std::size_t x = 0; x < w; ++x) {
            out.push_back(row[x * 4 + 2]);  // B
            out.push_back(row[x * 4 + 1]);  // G
            out.push_back(row[x * 4 + 0]);  // R
        }
        for (std::size_t pad = w * 3; pad < rowBytes; ++pad) out.push_back(0);
    }

    std::ofstream f(file, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
    return static_cast<bool>(f);
}

double fractionDifferingFrom(std::span<const std::uint8_t> rgba, std::uint8_t r, std::uint8_t g,
                             std::uint8_t b, int tolerance) {
    const std::size_t pixels = rgba.size() / 4;
    if (pixels == 0) return 0.0;
    std::size_t differing = 0;
    for (std::size_t i = 0; i < pixels; ++i) {
        const std::uint8_t* p = rgba.data() + i * 4;
        if (std::abs(p[0] - r) > tolerance || std::abs(p[1] - g) > tolerance ||
            std::abs(p[2] - b) > tolerance) {
            ++differing;
        }
    }
    return static_cast<double>(differing) / static_cast<double>(pixels);
}

}  // namespace pb
