// Platinum Banner - estate-wide asset reports (read-only).
#pragma once

#include <cstdint>
#include <map>
#include <ostream>
#include <string>
#include <vector>

#include "pb/package_catalog.h"

namespace pb::assets {

// The newest generation of every (package id, language) chain. Generations
// restate complete tables, so these files describe the current content.
std::vector<const PackageInfo*> newestGenerations(const PackageCatalog& catalog);

struct CatalogExportStats {
    std::size_t packages = 0;
    std::size_t entries = 0;
    std::size_t entriesWithData = 0;
    std::size_t entriesStartCompressed = 0;
    std::size_t packagesFailed = 0;
};

// One CSV row per entry of the newest generation of every chain:
// package,package_id,generation,language,entry,tag,type,subtype,class,size,
// first_block,first_block_compressed,class_tag
CatalogExportStats exportEntryCatalog(const PackageCatalog& catalog, std::ostream& csv);

struct AudioReportStats {
    std::size_t streamEntries = 0;      // class 8:21 with data, newest generations
    std::size_t readable = 0;           // read without a decompressor (or with one, if given)
    std::size_t needDecompression = 0;
    std::size_t wave = 0;               // parsed as RIFF/WAVE
    std::size_t sizeConsistent = 0;     // RIFF size + 8 == entry size
    std::size_t otherFailures = 0;
    double totalSeconds = 0.0;
    std::map<std::uint16_t, std::size_t> byFormatTag;
    std::map<std::uint32_t, std::size_t> bySampleRate;
    std::map<std::uint16_t, std::size_t> byChannels;
};

// Reads every class 8:21 entry in the newest generations (at most
// `maxPackages` packages if > 0) and writes one CSV row per readable WAVE:
// package,entry,tag,size,format_tag,channels,sample_rate,avg_bytes_per_sec,
// block_align,bits,fmt_size,data_size,seconds,size_consistent,chunks
AudioReportStats exportAudioReport(const PackageCatalog& catalog, std::ostream& csv,
                                   std::size_t maxPackages = 0,
                                   BlockDecompressor* decompressor = nullptr);

std::string summarize(const AudioReportStats& s);

}  // namespace pb::assets
