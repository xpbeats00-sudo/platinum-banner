// Platinum Banner - command-line options.
#pragma once

#include <filesystem>
#include <string>

namespace pb::app {

struct Options {
    // Display
    int width = 0;   // 0 = from settings
    int height = 0;
    bool warp = false;
    bool vsync = false;
    bool debugLayer = false;
    bool hidden = false;
    bool fullscreen = false;

    // Game
    std::string level = "test_arena";
    std::filesystem::path dataDir;  // default: <exe dir>/data
    std::filesystem::path userDir;  // default: %LOCALAPPDATA%/PlatinumBanner
    bool autoplay = false;          // scripted test driver plays the level
    bool expectMissionComplete = false;
    int simStepsPerFrame = 1;       // automation only
    bool mute = false;              // no audio device (automation is always muted)
    bool audioTest = false;         // play each effect once and exit

    // Automation and diagnostics
    long long smokeFrames = -1;  // >= 0: render this many frames then exit
    std::filesystem::path screenshot;
    std::filesystem::path logFile = "platinum_banner.log";
    bool verbose = false;
    bool help = false;

    // Package inspection (no window)
    std::filesystem::path packagesDir;
    std::filesystem::path packageInfo;
    long long extractEntry = -1;
    std::filesystem::path extractOut;
    std::filesystem::path oodleDll;
    std::filesystem::path catalogOut;
    std::filesystem::path audioReport;
    long long maxPackages = 0;
    std::string findText;       // --find-text: search decoded entries (UTF-8 and UTF-16LE)
    int destinyTextures = 0;        // --destiny-textures N: play mode with N real textures on the level
    long long exportTextures = -1; // --textures N: census, and export N decoded textures as BMP
    std::string findString;    // --find-string: search DECODED language string tables
    std::string nameFilter;    // --name-filter: only packages whose file name contains this
};

void printUsage();
// Returns false (after printing the reason) on invalid arguments.
bool parseArgs(int argc, char** argv, Options& out);

}  // namespace pb::app
