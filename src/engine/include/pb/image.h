// Platinum Banner - tiny image helpers for diagnostics.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>

namespace pb {

// Writes tightly packed RGBA8 (top row first) as a 24-bit BMP. Returns false
// on I/O failure or if the buffer size does not match width*height*4.
bool writeBmp(const std::filesystem::path& file, std::span<const std::uint8_t> rgba, int width,
              int height);

// Fraction [0, 1] of pixels whose RGB differs from (r, g, b) by more than
// `tolerance` in any channel. Used to assert a frame is not blank.
double fractionDifferingFrom(std::span<const std::uint8_t> rgba, std::uint8_t r, std::uint8_t g,
                             std::uint8_t b, int tolerance);

}  // namespace pb
