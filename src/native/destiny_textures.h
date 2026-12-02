// Platinum Banner - loads real Destiny textures from the user's own packages for the native engine.
#pragma once

#include <vector>

#include "options.h"
#include "pb/procedural.h"

namespace pb::app {

// Decodes up to opt.destinyTextures colour textures (BC1, BC3 or 8_8_8_8; power-of-two sizes
// 128..2048, aspect at most 4:1) from opt.packagesDir, through the user-supplied opt.oodleDll,
// from packages whose file name contains opt.nameFilter (default: the Tower's). Logs what it
// loaded. Returns an empty list (and logs why) when the packages or the runtime are missing.
std::vector<Image> loadDestinyTextures(const Options& opt);

}  // namespace pb::app
