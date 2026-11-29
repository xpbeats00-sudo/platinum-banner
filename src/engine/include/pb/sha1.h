// Platinum Banner - SHA-1 (FIPS 180-4). Used only for integrity checks of
// package tables and blocks, matching the digests stored in the container.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace pb {

using Sha1Digest = std::array<std::uint8_t, 20>;

Sha1Digest sha1(std::span<const std::byte> data);
std::string toHex(const Sha1Digest& digest);

}  // namespace pb
