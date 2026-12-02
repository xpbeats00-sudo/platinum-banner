#include "pb/asset_reports.h"

#include <format>
#include <tuple>

#include "pb/log.h"
#include "pb/package.h"
#include "pb/riff.h"

namespace pb::assets {

std::vector<const PackageInfo*> newestGenerations(const PackageCatalog& catalog) {
    std::map<std::pair<std::uint16_t, std::uint16_t>, const PackageInfo*> newest;
    for (const PackageInfo& p : catalog.packages()) {
        // Engine-registered duplicates (no id in the file name) are skipped in
        // favour of the id-named chain.
        if (p.fileNameParsed && !p.fileName.hasPackageId) continue;
        auto& slot = newest[{p.header.packageId, p.header.languageId}];
        if (!slot || p.header.patchId > slot->header.patchId) slot = &p;
    }
    std::vector<const PackageInfo*> out;
    out.reserve(newest.size());
    for (const auto& [key, p] : newest) out.push_back(p);
    return out;
}

CatalogExportStats exportEntryCatalog(const PackageCatalog& catalog, std::ostream& csv) {
    CatalogExportStats s;
    csv << "package,package_id,generation,language,entry,tag,type,subtype,class,size,"
           "first_block,first_block_compressed,class_tag\n";
    for (const PackageInfo* info : newestGenerations(catalog)) {
        Package pkg;
        std::string err;
        if (!pkg.open(info->path, err)) {
            ++s.packagesFailed;
            log::warn("catalog: cannot open {}: {}", info->path.filename().string(), err);
            continue;
        }
        ++s.packages;
        const std::string file = info->path.filename().string();
        const PackageHeader& h = pkg.header();
        for (std::uint32_t i = 0; i < pkg.entries().size(); ++i) {
            const PackageEntry& e = pkg.entries()[i];
            ++s.entries;
            if (e.size == 0) continue;
            ++s.entriesWithData;
            const bool comp = pkg.entryStartsCompressed(i);
            if (comp) ++s.entriesStartCompressed;
            const ResourceClassInfo cls = describeResourceClass(e.type(), e.subtype());
            csv << std::format("{},0x{:04x},{},{},{},0x{:08x},{},{},{},{},{},{},0x{:08x}\n", file,
                               h.packageId, h.patchId, h.languageId, i, makeTag(h.packageId, i),
                               e.type(), e.subtype(), cls.label ? cls.label : "", e.size,
                               e.blockIndex, comp ? 1 : 0, e.classTag);
        }
    }
    return s;
}

AudioReportStats exportAudioReport(const PackageCatalog& catalog, std::ostream& csv,
                                   std::size_t maxPackages, BlockDecompressor* decompressor) {
    AudioReportStats s;
    csv << "package,entry,tag,size,format_tag,channels,sample_rate,avg_bytes_per_sec,"
           "block_align,bits,fmt_size,data_size,seconds,size_consistent,chunks\n";
    std::vector<std::byte> data;
    std::size_t visited = 0;
    for (const PackageInfo* info : newestGenerations(catalog)) {
        if (maxPackages && visited >= maxPackages) break;
        Package pkg;
        std::string err;
        if (!pkg.open(info->path, err)) continue;
        bool any = false;
        const auto resolver = catalog.resolverFor(pkg.header());
        for (std::uint32_t i = 0; i < pkg.entries().size(); ++i) {
            const PackageEntry& e = pkg.entries()[i];
            if (e.size == 0 || e.type() != 8 || e.subtype() != 21) continue;
            any = true;
            ++s.streamEntries;
            const ReadStatus st = pkg.readEntry(i, data, resolver, decompressor);
            if (st == ReadStatus::CompressedBlock) {
                ++s.needDecompression;
                continue;
            }
            if (st != ReadStatus::Ok) {
                ++s.otherFailures;
                continue;
            }
            ++s.readable;
            const auto w = parseWave(data);
            if (!w) continue;
            ++s.wave;
            if (w->sizeConsistent) ++s.sizeConsistent;
            if (w->hasFmt) {
                ++s.byFormatTag[w->formatTag];
                ++s.bySampleRate[w->sampleRate];
                ++s.byChannels[w->channels];
            }
            s.totalSeconds += w->estimatedSeconds();
            std::string chunks;
            for (const RiffChunk& c : w->chunks) {
                if (!chunks.empty()) chunks += ' ';
                chunks += c.id;
            }
            csv << std::format("{},{},0x{:08x},{},0x{:04X},{},{},{},{},{},{},{},{:.3f},{},{}\n",
                               info->path.filename().string(), i, makeTag(pkg.header().packageId, i),
                               e.size, w->formatTag, w->channels, w->sampleRate,
                               w->avgBytesPerSecond, w->blockAlign, w->bitsPerSample, w->fmtSize,
                               w->dataSize, w->estimatedSeconds(), w->sizeConsistent ? 1 : 0, chunks);
        }
        if (any) ++visited;
    }
    return s;
}

std::string summarize(const AudioReportStats& s) {
    std::string out;
    out += std::format("Wwise stream entries (8:21), newest generations: {}\n", s.streamEntries);
    out += std::format("  readable now:            {}\n", s.readable);
    out += std::format("  need decompression:      {}\n", s.needDecompression);
    out += std::format("  other read failures:     {}\n", s.otherFailures);
    out += std::format("  parsed as RIFF/WAVE:     {}\n", s.wave);
    out += std::format("  RIFF size consistent:    {}\n", s.sizeConsistent);
    out += std::format("  estimated duration:      {:.1f} h (from declared byte rates)\n",
                       s.totalSeconds / 3600.0);
    out += "  format tags:";
    for (const auto& [tag, n] : s.byFormatTag) out += std::format("  {}={}", formatTagName(tag), n);
    out += "\n  sample rates:";
    for (const auto& [rate, n] : s.bySampleRate) out += std::format("  {}={}", rate, n);
    out += "\n  channels:";
    for (const auto& [ch, n] : s.byChannels) out += std::format("  {}={}", ch, n);
    out += "\n";
    return out;
}

}  // namespace pb::assets
