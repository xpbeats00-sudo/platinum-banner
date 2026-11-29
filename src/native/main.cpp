// Platinum Banner - native Windows runtime entry point.
//
// This executable is independent of any emulator. It currently hosts the
// platform, renderer and input foundations plus read-only package inspection.

#include <chrono>
#include <cstdlib>
#include <algorithm>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "pb/camera.h"
#include "pb/clock.h"
#include "pb/image.h"
#include "pb/asset_reports.h"
#include "pb/log.h"
#include "pb/oodle_runtime.h"
#include "pb/package.h"
#include "pb/package_catalog.h"
#include "pb/renderer.h"
#include "pb/window.h"
#include "scene.h"

// Used only to idle while minimized; avoids pulling <windows.h> into main.
extern "C" __declspec(dllimport) void __stdcall Sleep(unsigned long);

namespace {

struct Options {
    int width = 1280;
    int height = 720;
    bool warp = false;
    bool vsync = false;
    bool debugLayer = false;
    bool hidden = false;
    long long smokeFrames = -1;  // >= 0: render this many frames then exit
    std::filesystem::path logFile = "platinum_banner.log";
    std::filesystem::path screenshot;   // optional: BMP of the final smoke frame
    std::filesystem::path packagesDir;  // optional: print a catalog and exit
    std::filesystem::path packageInfo;  // optional: describe one package and exit
    long long extractEntry = -1;        // with --package-info: entry index to extract
    std::filesystem::path extractOut;   // destination for --extract-entry
    std::filesystem::path oodleDll;     // optional user-supplied decompression runtime
    std::filesystem::path catalogOut;   // with --packages: entry catalog CSV
    std::filesystem::path audioReport;  // with --packages: Wwise stream metadata CSV
    long long maxPackages = 0;          // limit for --audio-report (0 = all)
    bool verbose = false;
    bool help = false;
};

void printUsage() {
    std::cout <<
        "Platinum Banner native runtime\n"
        "  --width N --height N     initial client size (default 1280x720)\n"
        "  --vsync                  lock presentation to display refresh\n"
        "  --warp                   use the software (WARP) adapter\n"
        "  --debug-layer            enable the D3D12 debug layer if installed\n"
        "  --hidden                 do not show the window (automation)\n"
        "  --smoke-frames N         render N frames, then exit 0 (automation)\n"
        "  --screenshot FILE.bmp    with --smoke-frames: save the final frame and fail\n"
        "                           if it is blank\n"
        "  --log FILE               log file path (default platinum_banner.log)\n"
        "  --verbose                log at debug level\n"
        "  --packages DIR           print a summary of Tiger packages in DIR and exit\n"
        "  --package-info FILE      print header, table verification and statistics of\n"
        "                           one package and exit (add --packages DIR so\n"
        "                           blocks stored in older patch layers resolve)\n"
        "  --extract-entry N --out FILE   with --package-info: write entry N's bytes\n"
        "  --catalog-out FILE.csv   with --packages: one row per entry (newest patch layers)\n"
        "  --audio-report FILE.csv  with --packages: RIFF/WAVE metadata of audio streams\n"
        "  --max-packages N         limit --audio-report to N packages with audio\n"
        "  --oodle DLL              optional decompression runtime YOU supply (never bundled);\n"
        "                           without it compressed blocks stay unreadable\n"
        "Controls: click to capture mouse, WASD move, Space/Ctrl up/down, Shift fast,\n"
        "          Esc releases the mouse, Esc again quits. Xbox pad: sticks + triggers.\n";
}

bool parseArgs(int argc, char** argv, Options& o) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view a = argv[i];
        const auto next = [&](const char* name) -> const char* {
            if (i + 1 >= argc) {
                std::cerr << "missing value for " << name << "\n";
                return nullptr;
            }
            return argv[++i];
        };
        if (a == "--help" || a == "-h") { o.help = true; }
        else if (a == "--warp") { o.warp = true; }
        else if (a == "--vsync") { o.vsync = true; }
        else if (a == "--debug-layer") { o.debugLayer = true; }
        else if (a == "--hidden") { o.hidden = true; }
        else if (a == "--verbose") { o.verbose = true; }
        else if (a == "--width") { const char* v = next("--width"); if (!v) return false; o.width = std::atoi(v); }
        else if (a == "--height") { const char* v = next("--height"); if (!v) return false; o.height = std::atoi(v); }
        else if (a == "--smoke-frames") { const char* v = next("--smoke-frames"); if (!v) return false; o.smokeFrames = std::atoll(v); }
        else if (a == "--log") { const char* v = next("--log"); if (!v) return false; o.logFile = v; }
        else if (a == "--screenshot") { const char* v = next("--screenshot"); if (!v) return false; o.screenshot = v; }
        else if (a == "--package-info") { const char* v = next("--package-info"); if (!v) return false; o.packageInfo = v; }
        else if (a == "--extract-entry") { const char* v = next("--extract-entry"); if (!v) return false; o.extractEntry = std::atoll(v); }
        else if (a == "--out") { const char* v = next("--out"); if (!v) return false; o.extractOut = v; }
        else if (a == "--oodle") { const char* v = next("--oodle"); if (!v) return false; o.oodleDll = v; }
        else if (a == "--catalog-out") { const char* v = next("--catalog-out"); if (!v) return false; o.catalogOut = v; }
        else if (a == "--audio-report") { const char* v = next("--audio-report"); if (!v) return false; o.audioReport = v; }
        else if (a == "--max-packages") { const char* v = next("--max-packages"); if (!v) return false; o.maxPackages = std::atoll(v); }
        else if (a == "--packages") { const char* v = next("--packages"); if (!v) return false; o.packagesDir = v; }
        else {
            std::cerr << "unknown argument: " << a << "\n";
            return false;
        }
    }
    if (o.width < 64 || o.height < 64 || o.width > 16384 || o.height > 16384) {
        std::cerr << "invalid window size\n";
        return false;
    }
    return true;
}

std::unique_ptr<pb::assets::BlockDecompressor> loadDecompressor(const Options& opt, bool& failed) {
    failed = false;
    if (opt.oodleDll.empty()) return nullptr;
    std::string err;
    auto dec = pb::assets::loadOodleRuntime(opt.oodleDll, err);
    if (!dec) {
        std::cerr << "cannot use --oodle: " << err << "\n";
        failed = true;
    }
    return dec;
}

int runPackageSummary(const Options& opt) {
    namespace as = pb::assets;
    const as::PackageCatalog catalog = as::PackageCatalog::scan(opt.packagesDir);
    std::cout << catalog.summary();
    if (catalog.packages().empty()) return 2;
    bool decFailed = false;
    auto decompressor = loadDecompressor(opt, decFailed);
    if (decFailed) return 2;

    if (!opt.catalogOut.empty()) {
        std::ofstream csv(opt.catalogOut, std::ios::trunc);
        if (!csv) {
            std::cerr << "cannot write " << opt.catalogOut.string() << "\n";
            return 3;
        }
        const auto s = as::exportEntryCatalog(catalog, csv);
        std::cout << std::format("catalog: {} packages (newest patch layer of each chain), {} entries, "
                                 "{} with data, {} starting in a compressed block, {} packages failed -> {}\n",
                                 s.packages, s.entries, s.entriesWithData, s.entriesStartCompressed,
                                 s.packagesFailed, opt.catalogOut.string());
        if (s.packagesFailed) return 1;
    }
    if (!opt.audioReport.empty()) {
        std::ofstream csv(opt.audioReport, std::ios::trunc);
        if (!csv) {
            std::cerr << "cannot write " << opt.audioReport.string() << "\n";
            return 3;
        }
        const auto s = as::exportAudioReport(catalog, csv, static_cast<std::size_t>(opt.maxPackages),
                                             decompressor.get());
        std::cout << as::summarize(s) << "audio report -> " << opt.audioReport.string() << "\n";
        if (s.otherFailures) return 1;
    }
    return 0;
}

int runPackageInfo(const Options& opt) {
    namespace as = pb::assets;
    as::Package pkg;
    std::string err;
    if (!pkg.open(opt.packageInfo, err)) {
        std::cerr << "cannot open package: " << err << "\n";
        return 2;
    }
    const as::PackageHeader& h = pkg.header();
    const as::TableVerification& v = pkg.verification();
    std::size_t withData = 0, compressedBlocks = 0, startCompressed = 0;
    std::uint64_t logicalBytes = 0;
    std::map<std::uint32_t, std::size_t> classes;
    std::map<std::uint16_t, std::size_t> generations;
    for (std::uint32_t i = 0; i < pkg.entries().size(); ++i) {
        const as::PackageEntry& e = pkg.entries()[i];
        if (e.size == 0) continue;
        ++withData;
        logicalBytes += e.size;
        ++classes[e.classTag];
        if (pkg.entryStartsCompressed(i)) ++startCompressed;
    }
    for (const as::PackageBlock& b : pkg.blocks()) {
        compressedBlocks += b.compressed() ? 1 : 0;
        ++generations[b.generation];
    }
    const auto yn = [](bool b) { return b ? "ok" : "MISMATCH"; };
    std::cout << std::format("file:             {}\n", opt.packageInfo.filename().string())
              << std::format("package id:       0x{:04x}  generation {}  language {}\n", h.packageId, h.patchId, h.languageId)
              << std::format("content build:    {} rev {}  \"{}\"\n", h.buildId, h.contentRevision, h.buildString)
              << std::format("size field:       {}   layout: {}\n", yn(v.sizeFieldMatches), yn(v.layoutMatches))
              << std::format("table SHA-1:      entries {}  blocks {}  symbols {}\n", yn(v.entryTableHash), yn(v.blockTableHash), yn(v.symbolTableHash))
              << std::format("entries:          {} ({} with data, {} logical bytes)\n", pkg.entries().size(), withData, logicalBytes)
              << std::format("  first block compressed: {}   uncompressed: {}\n", startCompressed, withData - startCompressed)
              << std::format("blocks:           {} ({} Oodle-compressed)\n", pkg.blocks().size(), compressedBlocks)
              << std::format("symbols:          {}\n", h.symbols.count);
    std::cout << "blocks by owning generation:";
    for (const auto& [gen, n] : generations) std::cout << std::format("  gen{}={}", gen, n);
    std::cout << "\n";
    if (!pkg.namedTags().empty()) {
        std::cout << "named tags:\n";
        for (const as::NamedTag& t : pkg.namedTags()) {
            std::cout << std::format("  0x{:08x}  class 0x{:08x}  {}\n", t.tag, t.classTag, t.name);
        }
    }
    std::map<std::pair<int, int>, std::size_t> byClass;
    for (const as::PackageEntry& e : pkg.entries()) {
        if (e.size != 0) ++byClass[{e.type(), e.subtype()}];
    }
    std::cout << "entry classes (type:subtype):\n";
    for (const auto& [cls, n] : byClass) {
        const auto info = as::describeResourceClass(static_cast<std::uint8_t>(cls.first),
                                                    static_cast<std::uint8_t>(cls.second));
        std::cout << std::format("  {:>3}:{:<3} x{:<6} {}\n", cls.first, cls.second, n,
                                 info.label ? info.label : "(no label)");
    }
    std::vector<std::pair<std::size_t, std::uint32_t>> top;
    for (const auto& [tag, n] : classes) top.emplace_back(n, tag);
    std::sort(top.rbegin(), top.rend());
    std::cout << "most common class tags (meaning not decoded):\n";
    for (std::size_t i = 0; i < top.size() && i < 8; ++i) {
        std::cout << std::format("  0x{:08x}  x{}\n", top[i].second, top[i].first);
    }

    if (opt.extractEntry < 0) return v.ok() ? 0 : 1;
    if (opt.extractOut.empty()) {
        std::cerr << "--extract-entry requires --out FILE\n";
        return 64;
    }
    as::PackageCatalog catalog;
    as::Package::GenerationResolver resolver;
    if (!opt.packagesDir.empty()) {
        catalog = as::PackageCatalog::scan(opt.packagesDir);
        resolver = catalog.resolverFor(h);
    }
    bool decFailed = false;
    auto decompressor = loadDecompressor(opt, decFailed);
    if (decFailed) return 2;
    std::vector<std::byte> data;
    const as::ReadStatus st = pkg.readEntry(static_cast<std::uint32_t>(opt.extractEntry), data, resolver,
                                            decompressor.get());
    if (st != as::ReadStatus::Ok) {
        std::cerr << "cannot read entry " << opt.extractEntry << ": " << as::toString(st) << "\n";
        return 3;
    }
    std::ofstream out(opt.extractOut, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    if (!out) {
        std::cerr << "cannot write " << opt.extractOut.string() << "\n";
        return 3;
    }
    std::cout << std::format("entry {} -> {} ({} bytes, block hashes verified)\n", opt.extractEntry,
                             opt.extractOut.string(), data.size());
    return 0;
}

int runApp(const Options& opt) {
    namespace chr = std::chrono;

    pb::platform::WindowDesc wd;
    wd.width = opt.width;
    wd.height = opt.height;
    wd.visible = !opt.hidden;
    auto window = pb::platform::Window::create(wd);

    pb::render::RendererDesc rd;
    rd.windowHandle = window->nativeHandle();
    rd.width = window->width();
    rd.height = window->height();
    rd.useSoftwareAdapter = opt.warp;
    rd.vsync = opt.vsync;
    rd.debugLayer = opt.debugLayer;
    auto renderer = pb::render::Renderer::create(rd);

    pb::TestScene scene(renderer->unitCube());
    pb::Camera camera;
    camera.position = {-22.0f, -9.0f, 7.0f};
    camera.yaw = pb::radians(22.0f);
    camera.pitch = pb::radians(-14.0f);

    pb::FixedStepClock clock(1.0 / 60.0);
    std::vector<pb::render::DrawItem> drawList;

    auto last = chr::steady_clock::now();
    auto fpsWindowStart = last;
    long long fpsFrames = 0;
    long long totalFrames = 0;

    while (window->pump()) {
        const auto now = chr::steady_clock::now();
        const double dt = chr::duration<double>(now - last).count();
        last = now;

        const pb::InputState& in = window->input();
        if (in.wasPressed(pb::Key::Escape)) {
            if (in.mouseCaptured) window->setMouseCaptured(false);
            else window->requestClose();
        }
        if (in.mouseDown[0] && !in.mouseCaptured) window->setMouseCaptured(true);

        if (window->consumeResized()) {
            renderer->resize(window->width(), window->height());
            pb::log::debug("resized to {}x{}", window->width(), window->height());
        }

        // Camera is presentation-rate; simulation is fixed-step.
        pb::updateFlyCamera(camera, in, static_cast<float>(dt));
        // Automation runs advance exactly one step per frame so results do
        // not depend on machine speed.
        const int steps = opt.smokeFrames >= 0 ? 1 : clock.advance(dt);
        for (int i = 0; i < steps; ++i) scene.step(static_cast<float>(clock.step()));

        if (!window->minimized()) {
            scene.buildDrawList(opt.smokeFrames >= 0 ? 0.0f : static_cast<float>(clock.alpha()),
                                drawList);
            pb::render::FrameView view;
            view.viewProjection = camera.viewProjection(
                static_cast<float>(window->width()) / static_cast<float>(window->height()));
            const bool finalSmokeFrame =
                opt.smokeFrames >= 0 && totalFrames + 1 >= opt.smokeFrames;
            if (finalSmokeFrame && !opt.screenshot.empty()) renderer->requestCapture();
            renderer->render(view, drawList);
            if (finalSmokeFrame && !opt.screenshot.empty()) {
                std::vector<std::uint8_t> pixels;
                int w = 0, h = 0;
                if (!renderer->takeCapture(pixels, w, h) ||
                    !pb::writeBmp(opt.screenshot, pixels, w, h)) {
                    pb::log::error("failed to capture screenshot to {}", opt.screenshot.string());
                } else {
                    const auto c8 = [](float v) { return static_cast<std::uint8_t>(v * 255.0f + 0.5f); };
                    const double covered = pb::fractionDifferingFrom(
                        pixels, c8(view.clearColor.x), c8(view.clearColor.y), c8(view.clearColor.z), 2);
                    pb::log::info("screenshot {}x{} saved to {}; {:.1f}% of pixels covered by geometry",
                                  w, h, opt.screenshot.string(), covered * 100.0);
                    if (covered < 0.10) pb::log::error("frame is (nearly) blank");
                }
            }
            ++totalFrames;
            ++fpsFrames;
        } else {
            Sleep(16);
        }

        const double fpsElapsed = chr::duration<double>(now - fpsWindowStart).count();
        if (fpsElapsed >= 1.0) {
            const double fps = static_cast<double>(fpsFrames) / fpsElapsed;
            window->setTitle(std::format("Platinum Banner | {} | {:.0f} fps | {:.2f} ms",
                                         renderer->adapterName(), fps, 1000.0 / fps));
            fpsFrames = 0;
            fpsWindowStart = now;
        }

        if (opt.smokeFrames >= 0 && totalFrames >= opt.smokeFrames) {
            pb::log::info("smoke run complete: {} frames presented, {} draw calls in last frame",
                          renderer->stats().framesPresented, renderer->stats().drawCallsLastFrame);
            break;
        }
    }

    if (opt.smokeFrames >= 0) {
        const auto stats = renderer->stats();
        if (stats.framesPresented < static_cast<unsigned long long>(opt.smokeFrames) ||
            (opt.smokeFrames > 0 && stats.drawCallsLastFrame == 0)) {
            pb::log::error("smoke run failed: presented {} of {} frames", stats.framesPresented,
                           opt.smokeFrames);
            return 1;
        }
        if (pb::log::errorCount() > 0) return 1;
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    Options opt;
    if (!parseArgs(argc, argv, opt)) {
        printUsage();
        return 64;
    }
    if (opt.help) {
        printUsage();
        return 0;
    }

    pb::log::init(opt.logFile, opt.verbose ? pb::log::Level::Debug : pb::log::Level::Info);
    pb::log::info("Platinum Banner native runtime starting");

    int rc = 1;
    try {
        if (!opt.packageInfo.empty()) rc = runPackageInfo(opt);
        else if (!opt.packagesDir.empty()) rc = runPackageSummary(opt);
        else rc = runApp(opt);
    } catch (const std::exception& e) {
        pb::log::error("fatal: {}", e.what());
        rc = 1;
    }
    pb::log::info("exiting with code {}", rc);
    pb::log::shutdown();
    return rc;
}
