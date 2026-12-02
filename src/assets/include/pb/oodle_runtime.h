// Platinum Banner - optional, user-supplied Oodle runtime.
//
// Compressed package blocks are decoded by Oodle, a proprietary library. This
// project neither implements nor ships it. If the user supplies the runtime
// DLL from software they own, this loader binds to it at run time; otherwise
// everything still builds and runs, and compressed blocks stay unreadable.
//
// Call details (export name `OodleLZ_Decompress`, 14 arguments, the values
// passed) follow D1 Reimagined's documented use in scripts/d1_pkg.py; the
// lizardpeter/destiny-1 notes report that `oo2core_3_win64.dll` decodes these
// blocks. NOT verified in this project: no runtime has been supplied here.
#pragma once

#include <filesystem>
#include <memory>
#include <string>

#include "pb/package.h"

namespace pb::assets {

// Returns nullptr and fills `error` if the file cannot be loaded or does not
// export the expected function. The DLL is loaded from the exact path given.
std::unique_ptr<BlockDecompressor> loadOodleRuntime(const std::filesystem::path& dll,
                                                    std::string& error);

}  // namespace pb::assets
