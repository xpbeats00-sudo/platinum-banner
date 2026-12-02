// Platinum Banner - catalog of Tiger packages found in a directory.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "pb/package.h"
#include "pb/package_header.h"

namespace pb::assets {

struct PackageInfo {
    std::filesystem::path path;
    std::uintmax_t sizeBytes = 0;
    PackageHeader header;
    PackageFileName fileName;   // valid only if fileNameParsed
    bool fileNameParsed = false;
    // Header ids agree with the ids encoded in the file name.
    bool consistent = false;
};

struct BuildSummary {
    std::uint32_t buildId = 0;
    std::string buildString;
    std::size_t packageCount = 0;
};

class PackageCatalog {
public:
    // Opens every *.pkg in `directory` read-only and parses its header.
    // Unreadable or unrecognised files are recorded in rejected().
    static PackageCatalog scan(const std::filesystem::path& directory);

    const std::vector<PackageInfo>& packages() const { return packages_; }
    const std::vector<std::filesystem::path>& rejected() const { return rejected_; }

    // File holding `generation` of the (packageId, languageId) chain, or an
    // empty path. Block records name the generation that physically stores
    // their bytes, so reading a patched package needs its older layers.
    std::filesystem::path findGeneration(std::uint16_t packageId, std::uint16_t languageId,
                                         std::uint16_t generation) const;
    // Resolver bound to this catalog; the catalog must outlive it.
    Package::GenerationResolver resolverFor(const PackageHeader& header) const;

    std::uintmax_t totalBytes() const;
    std::size_t distinctPackageIds() const;
    std::size_t inconsistentCount() const;
    // Sorted ascending by build id.
    std::vector<BuildSummary> builds() const;
    // Highest build id across all packages (0 if empty): the content build.
    std::uint32_t newestBuildId() const;

    // Human-readable multi-line report.
    std::string summary() const;

private:
    std::vector<PackageInfo> packages_;
    std::vector<std::filesystem::path> rejected_;
};

}  // namespace pb::assets
