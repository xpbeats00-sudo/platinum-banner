#include "pb/package_catalog.h"

#include <algorithm>
#include <array>
#include <format>
#include <fstream>
#include <map>
#include <set>

#include "pb/log.h"

namespace pb::assets {

PackageCatalog PackageCatalog::scan(const std::filesystem::path& directory) {
    PackageCatalog catalog;
    std::error_code ec;
    if (!std::filesystem::is_directory(directory, ec)) {
        log::error("package directory not found: {}", directory.string());
        return catalog;
    }

    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(directory, ec)) {
        if (entry.is_regular_file() && entry.path().extension() == ".pkg") {
            files.push_back(entry.path());
        }
    }
    std::sort(files.begin(), files.end());

    for (const auto& path : files) {
        std::array<std::byte, kPackageHeaderSize> buffer{};
        std::ifstream in(path, std::ios::binary);  // read-only by construction
        in.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
        const auto got = static_cast<std::size_t>(in.gcount());

        const auto header = parsePackageHeader(std::span(buffer.data(), got));
        if (!header || !header->isD1Ps4()) {
            catalog.rejected_.push_back(path);
            continue;
        }

        PackageInfo info;
        info.path = path;
        info.sizeBytes = std::filesystem::file_size(path, ec);
        info.header = *header;
        if (const auto name = parsePackageFileName(path.filename().string())) {
            info.fileName = *name;
            info.fileNameParsed = true;
            info.consistent =
                (!name->hasPackageId || name->packageId == header->packageId) &&
                name->patchId == header->patchId &&
                languageIdForSuffix(name->language) == header->languageId;
        }
        catalog.packages_.push_back(std::move(info));
    }
    return catalog;
}

std::filesystem::path PackageCatalog::findGeneration(std::uint16_t packageId,
                                                     std::uint16_t languageId,
                                                     std::uint16_t generation) const {
    const PackageInfo* fallback = nullptr;
    for (const auto& p : packages_) {
        if (p.header.packageId != packageId || p.header.languageId != languageId ||
            p.header.patchId != generation) {
            continue;
        }
        // The three engine-registered packages ship twice under the same
        // (id, language, generation); prefer the id-named file.
        if (p.fileNameParsed && p.fileName.hasPackageId) return p.path;
        if (!fallback) fallback = &p;
    }
    return fallback ? fallback->path : std::filesystem::path{};
}

Package::GenerationResolver PackageCatalog::resolverFor(const PackageHeader& header) const {
    return [this, id = header.packageId, lang = header.languageId](std::uint16_t generation) {
        return findGeneration(id, lang, generation);
    };
}

std::uintmax_t PackageCatalog::totalBytes() const {
    std::uintmax_t total = 0;
    for (const auto& p : packages_) total += p.sizeBytes;
    return total;
}

std::size_t PackageCatalog::distinctPackageIds() const {
    std::set<std::uint16_t> ids;
    for (const auto& p : packages_) ids.insert(p.header.packageId);
    return ids.size();
}

std::size_t PackageCatalog::inconsistentCount() const {
    return static_cast<std::size_t>(std::count_if(
        packages_.begin(), packages_.end(), [](const PackageInfo& p) { return !p.consistent; }));
}

std::vector<BuildSummary> PackageCatalog::builds() const {
    std::map<std::uint32_t, BuildSummary> byBuild;
    for (const auto& p : packages_) {
        BuildSummary& b = byBuild[p.header.buildId];
        b.buildId = p.header.buildId;
        if (b.buildString.empty()) b.buildString = p.header.buildString;
        ++b.packageCount;
    }
    std::vector<BuildSummary> out;
    out.reserve(byBuild.size());
    for (auto& [id, b] : byBuild) out.push_back(std::move(b));
    return out;
}

std::uint32_t PackageCatalog::newestBuildId() const {
    std::uint32_t newest = 0;
    for (const auto& p : packages_) newest = std::max(newest, p.header.buildId);
    return newest;
}

std::string PackageCatalog::summary() const {
    std::string s;
    s += std::format("packages:            {}\n", packages_.size());
    s += std::format("rejected files:      {}\n", rejected_.size());
    s += std::format("total size:          {:.2f} GiB ({} bytes)\n",
                     static_cast<double>(totalBytes()) / (1024.0 * 1024.0 * 1024.0), totalBytes());
    s += std::format("distinct package ids: {}\n", distinctPackageIds());
    s += std::format("name/header mismatches: {}\n", inconsistentCount());
    s += std::format("newest content build: {}\n", newestBuildId());
    s += "builds:\n";
    for (const auto& b : builds()) {
        s += std::format("  {:>6}  x{:<5} {}\n", b.buildId, b.packageCount, b.buildString);
    }
    return s;
}

}  // namespace pb::assets
