// Platinum Banner - finds a Texture2D's pixel data through its entry references and decodes it.
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "pb/package.h"
#include "pb/package_catalog.h"
#include "pb/texture.h"

namespace pb::assets {

struct ResolvedTexture {
    Ps4TextureHeader header;
    std::vector<std::byte> data;  // tiled pixel data (first mip level first)
    std::string chain;            // e.g. "32:1 -> 65:1 -> 5:1"
};

struct DecodedTexture {
    Ps4TextureHeader header;
    std::vector<std::uint8_t> rgba;  // width * height * 4, top row first
};

// Resolves references across the newest generation of every package in the catalog. Packages it
// opens are kept open for its lifetime. The catalog must outlive it.
class TextureResolver {
public:
    TextureResolver(const PackageCatalog& catalog, BlockDecompressor* decompressor);

    // `pkg` must be open; `entry` must be a 32:1 header. `why` receives the reason on failure.
    std::optional<ResolvedTexture> resolve(const Package& pkg, std::uint32_t entry, std::string* why = nullptr);
    std::optional<DecodedTexture> decode(const Package& pkg, std::uint32_t entry, std::string* why = nullptr);

private:
    const Package* packageFor(std::uint16_t packageId, std::uint16_t languageId);

    const PackageCatalog& catalog_;
    BlockDecompressor* decompressor_;
    std::map<std::pair<std::uint16_t, std::uint16_t>, const PackageInfo*> newest_;
    std::map<std::pair<std::uint16_t, std::uint16_t>, std::unique_ptr<Package>> open_;
};

}  // namespace pb::assets
