#include "options.h"

#include <cstdlib>
#include <iostream>
#include <string_view>

namespace pb::app {

void printUsage() {
    std::cout <<
        "Platinum Banner native runtime (independent of any emulator)\n"
        "\n"
        "Play (default): runs a level with the native engine. The bundled level and\n"
        "definitions are original PLACEHOLDER content for exercising the engine.\n"
        "  --level NAME             level file data/levels/NAME.lvl (default test_arena)\n"
        "  --data DIR               data directory (default: next to the executable)\n"
        "  --user-dir DIR           settings and saves (default: %LOCALAPPDATA%\\PlatinumBanner)\n"
        "  --width N --height N     window client size (default from settings)\n"
        "  --fullscreen             start in borderless fullscreen (F11 toggles)\n"
        "  --vsync                  lock presentation to display refresh\n"
        "  --warp                   use the software (WARP) adapter\n"
        "  --debug-layer            enable the D3D12 debug layer if installed\n"
        "  --mute                   no sound\n"
        "  --destiny-textures N     dress the level in N real Destiny textures decoded from YOUR\n"
        "                           packages (needs --packages DIR and --oodle DLL; --name-filter\n"
        "                           picks the packages, default ps4_city_tower)\n"
        "\n"
        "Automation:\n"
        "  --audio-test             play each placeholder effect once (exit 77 if no device)\n"
        "  --hidden                 do not show the window\n"
        "  --smoke-frames N         render N frames, then exit 0 on success\n"
        "  --screenshot FILE.bmp    with --smoke-frames: save the final frame; fail if blank\n"
        "  --autoplay               a scripted test driver plays the level\n"
        "  --sim-steps-per-frame N  automation: fixed simulation steps per frame (default 1)\n"
        "  --expect-mission-complete  exit 1 unless the level's mission completes\n"
        "  --log FILE               log file (default platinum_banner.log)\n"
        "  --verbose                log at debug level\n"
        "\n"
        "Package inspection (no window):\n"
        "  --packages DIR           summary of Tiger packages in DIR\n"
        "  --catalog-out FILE.csv   with --packages: one row per entry (newest patch layers)\n"
        "  --audio-report FILE.csv  with --packages: RIFF/WAVE metadata of audio streams\n"
        "  --max-packages N         limit --audio-report to N packages with audio\n"
        "  --find-text TEXT         with --packages: search decoded entries for TEXT (UTF-8 and\n"
        "                           UTF-16LE) in the newest patch layers; prints package, entry,\n"
        "                           offset and surrounding bytes\n"
        "  --textures N             with --packages: census of Texture2D headers (class 32:1), their\n"
        "                           data references and formats; decode and write the first N as\n"
        "                           BMP to --out DIR (needs --oodle for compressed data)\n"
        "  --find-string TEXT       with --packages: search decoded language string tables; prints\n"
        "                           each matching string with its parts (shift, format flag)\n"
        "  --name-filter STR        with --find-text/--find-string: only packages whose file name contains STR\n"
        "  --package-info FILE      header, verification and statistics of one package\n"
        "  --extract-entry N --out FILE   with --package-info: write entry N's bytes\n"
        "  --oodle DLL              optional decompression runtime YOU supply (never bundled)\n"
        "\n"
        "Controls (rebindable in settings.ini [bindings]): WASD move, mouse look,\n"
        "Space jump, Shift sprint, Ctrl/C crouch, LMB fire, R reload, E interact,\n"
        "1-3/Q weapons, F1 camera, F5 quick save, F9 quick load, F11 fullscreen,\n"
        "Esc release mouse (Esc again quits). Xbox controller supported.\n";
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
#define PB_VALUE(flag, stmt)                   \
    else if (a == flag) {                      \
        const char* v = next(flag);            \
        if (!v) return false;                  \
        stmt;                                  \
    }
        if (a == "--help" || a == "-h") { o.help = true; }
        else if (a == "--warp") { o.warp = true; }
        else if (a == "--vsync") { o.vsync = true; }
        else if (a == "--debug-layer") { o.debugLayer = true; }
        else if (a == "--hidden") { o.hidden = true; }
        else if (a == "--fullscreen") { o.fullscreen = true; }
        else if (a == "--verbose") { o.verbose = true; }
        else if (a == "--autoplay") { o.autoplay = true; }
        else if (a == "--expect-mission-complete") { o.expectMissionComplete = true; }
        else if (a == "--mute") { o.mute = true; }
        else if (a == "--audio-test") { o.audioTest = true; }
        PB_VALUE("--width", o.width = std::atoi(v))
        PB_VALUE("--height", o.height = std::atoi(v))
        PB_VALUE("--level", o.level = v)
        PB_VALUE("--data", o.dataDir = v)
        PB_VALUE("--user-dir", o.userDir = v)
        PB_VALUE("--sim-steps-per-frame", o.simStepsPerFrame = std::atoi(v))
        PB_VALUE("--smoke-frames", o.smokeFrames = std::atoll(v))
        PB_VALUE("--screenshot", o.screenshot = v)
        PB_VALUE("--log", o.logFile = v)
        PB_VALUE("--packages", o.packagesDir = v)
        PB_VALUE("--package-info", o.packageInfo = v)
        PB_VALUE("--extract-entry", o.extractEntry = std::atoll(v))
        PB_VALUE("--out", o.extractOut = v)
        PB_VALUE("--oodle", o.oodleDll = v)
        PB_VALUE("--catalog-out", o.catalogOut = v)
        PB_VALUE("--audio-report", o.audioReport = v)
        PB_VALUE("--max-packages", o.maxPackages = std::atoll(v))
        PB_VALUE("--find-text", o.findText = v)
        PB_VALUE("--find-string", o.findString = v)
        PB_VALUE("--textures", o.exportTextures = std::atoll(v))
        PB_VALUE("--destiny-textures", o.destinyTextures = std::atoi(v))
        PB_VALUE("--name-filter", o.nameFilter = v)
        else {
            std::cerr << "unknown argument: " << a << "\n";
            return false;
        }
#undef PB_VALUE
    }
    if ((o.width != 0 && (o.width < 64 || o.width > 16384)) || (o.height != 0 && (o.height < 64 || o.height > 16384))) {
        std::cerr << "invalid window size\n";
        return false;
    }
    if (o.simStepsPerFrame < 1 || o.simStepsPerFrame > 64) {
        std::cerr << "--sim-steps-per-frame must be 1..64\n";
        return false;
    }
    if (o.level.find_first_of("/\\.") != std::string::npos) {
        std::cerr << "--level takes a name, not a path\n";
        return false;
    }
    return true;
}

}  // namespace pb::app
