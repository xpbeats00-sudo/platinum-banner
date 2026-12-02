// Platinum Banner - native Windows runtime entry point.
//
// A standalone Win32 + Direct3D 12 executable. It does not load, embed or
// depend on any emulator. Modes: play a level (default) or inspect packages.

#include <exception>

#include "game_app.h"
#include "options.h"
#include "package_commands.h"
#include "pb/log.h"

int main(int argc, char** argv) {
    pb::app::Options opt;
    if (!pb::app::parseArgs(argc, argv, opt)) {
        pb::app::printUsage();
        return 64;
    }
    if (opt.help) {
        pb::app::printUsage();
        return 0;
    }

    pb::log::init(opt.logFile, opt.verbose ? pb::log::Level::Debug : pb::log::Level::Info);
    pb::log::info("Platinum Banner native runtime starting");

    int rc = 1;
    try {
        if (!opt.packageInfo.empty()) rc = pb::app::runPackageInfo(opt);
        else if (!opt.packagesDir.empty() && opt.destinyTextures <= 0) rc = pb::app::runPackageSummary(opt);
        else if (opt.audioTest) rc = pb::app::runAudioTest();
        else rc = pb::app::runGame(opt);
    } catch (const std::exception& e) {
        pb::log::error("fatal: {}", e.what());
        rc = 1;
    }
    pb::log::info("exiting with code {}", rc);
    pb::log::shutdown();
    return rc;
}
