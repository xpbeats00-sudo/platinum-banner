// Platinum Banner - the native play loop.
#pragma once

#include "options.h"

namespace pb::app {

// Runs the selected level. Returns the process exit code.
int runGame(const Options& opt);
// --audio-test: 0 = passed, 77 = no audio device (skip), 1 = failed.
int runAudioTest();

}  // namespace pb::app
