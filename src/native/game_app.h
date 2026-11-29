// Platinum Banner - the native play loop.
#pragma once

#include "options.h"

namespace pb::app {

// Runs the selected level. Returns the process exit code.
int runGame(const Options& opt);

}  // namespace pb::app
