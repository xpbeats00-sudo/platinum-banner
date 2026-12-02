#include "pb/texture_resolver.h"

#include <format>

#include "pb/asset_reports.h"

namespace pb::assets {

TextureResolver::TextureResolver(const PackageCatalog& catalog, BlockDecompressor* decompressor)
    : catalog_(catalog), decompressor_(decompressor) {
    for (const PackageInfo* info : newestGenerations(catalog)) {
        newest_[{info->header.packageId, info->header.languageId}] = info;
    }
}

const Package* TextureResolver::packageFor(std::uint16_t packageId, std::uint16_t languageId) {
    for (const std::uint16_t lang : {languageId, std::uint16_t{0}}) {
        const auto key = std::make_pair(packageId, lang);
        if (auto it = open_.find(key); it != open_.end()) return it->second.get();
        const auto info = newest_.find(key);
        if (info == newest_.end()) continue;
        auto pkg = std::make_unique<Package>();
        std::string err;
        if (!pkg->open(info->second->path, err)) return nullptr;
        return (open_[key] = std::move(pkg)).get();
    }
    return nullptr;
}

std::optional<ResolvedTexture> TextureResolver::resolve(const Package& pkg, std::uint32_t entry, std::string* why) {
    const auto fail = [&](std::string reason) -> std::optional<ResolvedTexture> {
        if (why) *why = std::move(reason);
        return std::nullopt;
    };
    if (entry >= pkg.entries().size()) return fail("no such entry");
    const PackageEntry& head = pkg.entries()[entry];
    if (head.type() != 32 || head.subtype() != 1) return fail("not a Texture2D header (32:1)");
    std::vector<std::byte> bytes;
    if (pkg.readEntry(entry, bytes, catalog_.resolverFor(pkg.header()), decompressor_) != ReadStatus::Ok) {
        return fail("header unreadable");
    }
    ResolvedTexture out;
    const auto h = parsePs4TextureHeader(bytes);
    if (!h) return fail("header without the 0xBEEFCAFE magic");
    out.header = *h;
    out.chain = "32:1";
    // The entry record's first word references the next entry: 1:1 data, or 65:1 whose own
    // reference is the 5:1 data.
    std::uint32_t ref = head.classTag;
    const std::uint16_t lang = pkg.header().languageId;
    for (int hop = 0; hop < 2; ++hop) {
        const Package* target = packageFor(tagPackageId(ref), lang);
        if (!target || tagEntryIndex(ref) >= target->entries().size()) return fail(std::format("reference {:#010x} not found", ref));
        const PackageEntry& te = target->entries()[tagEntryIndex(ref)];
        out.chain += std::format(" -> {}:{}", te.type(), te.subtype());
        if (te.type() == 65 && te.subtype() == 1 && hop == 0) {
            ref = te.classTag;
            continue;
        }
        if (!((te.type() == 1 || te.type() == 5) && te.subtype() == 1)) return fail("unexpected data class " + out.chain);
        if (target->readEntry(tagEntryIndex(ref), out.data, catalog_.resolverFor(target->header()), decompressor_) != ReadStatus::Ok) {
            return fail("data unreadable");
        }
        return out;
    }
    return fail("reference chain too long " + out.chain);
}

std::optional<DecodedTexture> TextureResolver::decode(const Package& pkg, std::uint32_t entry, std::string* why) {
    auto r = resolve(pkg, entry, why);
    if (!r) return std::nullopt;
    const auto linear = untilePs4(r->data, r->header.width, r->header.height, r->header.format);
    if (linear.empty()) {
        if (why) *why = "data too small for the tiled surface";
        return std::nullopt;
    }
    DecodedTexture out{r->header, decodeToRgba(linear, r->header.width, r->header.height, r->header.format)};
    if (out.rgba.empty()) {
        if (why) *why = std::string("format not decoded: ") + gcnFormatName(r->header.format);
        return std::nullopt;
    }
    return out;
}

}  // namespace pb::assets
