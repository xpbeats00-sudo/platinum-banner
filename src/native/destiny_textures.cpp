#include "destiny_textures.h"

#include <algorithm>
#include <bit>
#include <string>

#include "pb/asset_reports.h"
#include "pb/log.h"
#include "pb/oodle_runtime.h"
#include "pb/package.h"
#include "pb/package_catalog.h"
#include "pb/texture_resolver.h"

namespace pb::app {
namespace {

bool usableColourTexture(const assets::Ps4TextureHeader& h) {
    const auto f = static_cast<assets::GcnFormat>(h.format);
    if (f != assets::GcnFormat::Bc1 && f != assets::GcnFormat::Bc3 && f != assets::GcnFormat::Fmt8_8_8_8) return false;
    if (!std::has_single_bit(static_cast<unsigned>(h.width)) || !std::has_single_bit(static_cast<unsigned>(h.height))) return false;
    if (h.width < 128 || h.height < 128 || h.width > 2048 || h.height > 2048) return false;
    const int longer = std::max(h.width, h.height), shorter = std::min(h.width, h.height);
    return longer <= 4 * shorter && h.depth <= 1 && h.arraySize <= 1;
}

}  // namespace

std::vector<Image> loadDestinyTextures(const Options& opt) {
    std::vector<Image> out;
    if (opt.destinyTextures <= 0) return out;
    if (opt.packagesDir.empty() || opt.oodleDll.empty()) {
        log::warn("Destiny textures: need --packages DIR and --oodle DLL; using the placeholder textures");
        return out;
    }
    std::string err;
    auto oodle = assets::loadOodleRuntime(opt.oodleDll, err);
    if (!oodle) {
        log::warn("Destiny textures: {}; using the placeholder textures", err);
        return out;
    }
    const auto catalog = assets::PackageCatalog::scan(opt.packagesDir);
    if (catalog.packages().empty()) {
        log::warn("Destiny textures: no packages in {}", opt.packagesDir.string());
        return out;
    }
    const std::string filter = opt.nameFilter.empty() ? "ps4_city_tower" : opt.nameFilter;
    assets::TextureResolver textures(catalog, oodle.get());
    std::vector<std::byte> header;
    std::size_t considered = 0;
    for (const assets::PackageInfo* info : assets::newestGenerations(catalog)) {
        if (out.size() >= static_cast<std::size_t>(opt.destinyTextures)) break;
        const std::string file = info->path.filename().string();
        if (file.find(filter) == std::string::npos) continue;
        assets::Package pkg;
        if (!pkg.open(info->path, err)) continue;
        const auto resolver = catalog.resolverFor(pkg.header());
        for (std::uint32_t e = 0; e < pkg.entries().size() && out.size() < static_cast<std::size_t>(opt.destinyTextures); ++e) {
            const assets::PackageEntry& en = pkg.entries()[e];
            if (en.size == 0 || en.type() != 32 || en.subtype() != 1) continue;
            // Read the 60-byte header first so unusable textures cost nothing more.
            if (pkg.readEntry(e, header, resolver, oodle.get()) != assets::ReadStatus::Ok) continue;
            const auto h = assets::parsePs4TextureHeader(header);
            if (!h || !usableColourTexture(*h)) continue;
            ++considered;
            std::string why;
            auto t = textures.decode(pkg, e, &why);
            if (!t) {
                log::debug("Destiny texture {} entry {} skipped: {}", file, e, why);
                continue;
            }
            log::info("Destiny texture {}: {} entry {} ({}x{} {})", out.size(), file, e, t->header.width, t->header.height,
                      assets::gcnFormatName(t->header.format));
            Image img;
            img.width = t->header.width;
            img.height = t->header.height;
            img.rgba = std::move(t->rgba);
            // Opaque surfaces: an alpha channel would only matter for blending, which the level does not use.
            for (std::size_t i = 3; i < img.rgba.size(); i += 4) img.rgba[i] = 255;
            out.push_back(std::move(img));
        }
    }
    log::info("Destiny textures: {} loaded from packages matching '{}' ({} candidates decoded)", out.size(), filter, considered);
    return out;
}

}  // namespace pb::app
