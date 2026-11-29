#include "pb/procedural.h"

#include <algorithm>

namespace pb {
namespace {

void putPixel(Image& img, int x, int y, std::uint32_t rgb) {
    const std::size_t i = (static_cast<std::size_t>(y) * static_cast<std::size_t>(img.width) +
                           static_cast<std::size_t>(x)) * 4;
    img.rgba[i + 0] = static_cast<std::uint8_t>((rgb >> 16) & 0xFF);
    img.rgba[i + 1] = static_cast<std::uint8_t>((rgb >> 8) & 0xFF);
    img.rgba[i + 2] = static_cast<std::uint8_t>(rgb & 0xFF);
    img.rgba[i + 3] = 0xFF;
}

Image blank(int size) {
    Image img;
    img.width = size;
    img.height = size;
    img.rgba.assign(static_cast<std::size_t>(size) * static_cast<std::size_t>(size) * 4, 0);
    return img;
}

}  // namespace

Image makeChecker(int size, int cells, std::uint32_t a, std::uint32_t b) {
    Image img = blank(size);
    const int cell = size / (cells > 0 ? cells : 1);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            putPixel(img, x, y, (((x / cell) + (y / cell)) & 1) ? b : a);
        }
    }
    return img;
}

Image makeGrid(int size, int cells, std::uint32_t base, std::uint32_t line, int lineWidth) {
    Image img = blank(size);
    const int cell = size / (cells > 0 ? cells : 1);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const bool onLine = (x % cell) < lineWidth || (y % cell) < lineWidth;
            putPixel(img, x, y, onLine ? line : base);
        }
    }
    return img;
}

std::vector<Image> buildMipChain(const Image& base) {
    std::vector<Image> chain{base};
    while (chain.back().width > 1 || chain.back().height > 1) {
        const Image& src = chain.back();
        Image dst;
        dst.width = src.width > 1 ? src.width / 2 : 1;
        dst.height = src.height > 1 ? src.height / 2 : 1;
        dst.rgba.resize(static_cast<std::size_t>(dst.width) * static_cast<std::size_t>(dst.height) * 4);
        for (int y = 0; y < dst.height; ++y) {
            for (int x = 0; x < dst.width; ++x) {
                for (int c = 0; c < 4; ++c) {
                    unsigned sum = 0;
                    for (int dy = 0; dy < 2; ++dy) {
                        for (int dx = 0; dx < 2; ++dx) {
                            const int sx = std::min(x * 2 + dx, src.width - 1);
                            const int sy = std::min(y * 2 + dy, src.height - 1);
                            sum += src.rgba[(static_cast<std::size_t>(sy) * static_cast<std::size_t>(src.width) +
                                             static_cast<std::size_t>(sx)) * 4 + static_cast<std::size_t>(c)];
                        }
                    }
                    dst.rgba[(static_cast<std::size_t>(y) * static_cast<std::size_t>(dst.width) +
                              static_cast<std::size_t>(x)) * 4 + static_cast<std::size_t>(c)] =
                        static_cast<std::uint8_t>((sum + 2) / 4);
                }
            }
        }
        chain.push_back(std::move(dst));
    }
    return chain;
}

MeshData makeUnitCube() {
    // Each face: normal n with tangents u, v such that cross(u, v) == n, giving
    // counter-clockwise winding when viewed from outside.
    struct Face { Vec3 n, u, v; };
    const Face faces[6] = {
        {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}},  {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
        {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}},  {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},  {{0, 0, -1}, {0, 1, 0}, {1, 0, 0}},
    };
    MeshData m;
    for (const Face& f : faces) {
        const auto base = static_cast<std::uint32_t>(m.vertices.size());
        const Vec3 c = f.n * 0.5f, u = f.u * 0.5f, v = f.v * 0.5f;
        m.vertices.push_back({c - u - v, f.n, {0, 1}});
        m.vertices.push_back({c + u - v, f.n, {1, 1}});
        m.vertices.push_back({c + u + v, f.n, {1, 0}});
        m.vertices.push_back({c - u + v, f.n, {0, 0}});
        for (std::uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) m.indices.push_back(base + i);
    }
    return m;
}

}  // namespace pb
