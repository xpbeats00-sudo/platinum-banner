# Reusable Systems — upstream reuse matrix

Status date: 2026-11-29 (end of sprint, commit `b2b4506`). Upstream sources
are pinned, unmodified submodules under `third_party/`. **No upstream source
code has been copied into `src/`, `tests/` or `tools/`.** Reuse happens as (a)
independent implementations of documented facts, each re-verified on the
supplied data, or (b) running an upstream tool as a separate process.

## Matrix

| System | Original repository | Original file / module | Licence | Compatibility with this project | Modifications | Integration result | Test evidence |
|---|---|---|---|---|---|---|---|
| Tiger package container format (header, tables, tags, generations) | d1preservation `59ffd07` | `design/content-and-packages.md` §2 | repo GPL-2.0-or-later; doc grant unclear | facts re-verified on 2,105/2,105 supplied packages | none (facts only) | **Integrated** as original C++ in `src/assets` | `gamedata_catalog`; synthetic-package unit tests |
| Package reader / verifier / manifest tool | D1 Reimagined `834bbbb` | `ps4/d1-server/crates/d1-pkg` | GPL-2.0-or-later | runs on Windows; agrees with our reader | none | **Used as separate tool** (cross-check) | `d1-pkg verify --blocks`: 964,151 blocks ok |
| Entry `+0x04` type/subtype split and resource-class map | lizardpeter/destiny-1 `74651d3` | `spec/D1_TIGER_PACKAGE_v24.md`, `spec/D1_RESOURCE_CLASSES.md` | **none** (no licence) | facts verified on supplied data | none (facts only; no code read into ours) | **Integrated** as `PackageEntry::type()/subtype()` and labels | 32 classes / 6,558,338 entries; Wwise streams RIFF 166,669/166,669 |
| Decoded block size rule (furthest entry end, 0x4000 quantum, 0x40000 cap) | D1 Reimagined (citing lizardpeter) | `scripts/d1_pkg.py` `raw_size` | GPL-2.0-or-later | applies to the same container | none (facts only) | **Integrated** as `Package::decodedBlockSize` | synthetic-codec unit test; not exercised on real compressed blocks (no runtime) |
| Oodle call convention (export, 14 arguments, values) | D1 Reimagined | `scripts/d1_pkg.py` `Oodle` | GPL-2.0-or-later | Windows x64 DLL loading | none (facts only) | **Integrated** as optional loader `pb/oodle_runtime.h`; no DLL bundled | loader failure-path tests; **never run with a real runtime** |
| Named-tag record (0x44 bytes) | d1preservation / D1R docs | `design/content-and-packages.md` | as above | verified on supplied data | none | **Integrated** | 4,878 tags, 4,846 own-package, all printable |
| Executable build registry (pinned hashes) | D1 Reimagined | `ps4/capture-rig/builds.json` | GPL-2.0-or-later | read as data | none | **Used** by `tools/validate_executable.py` | 9 unit tests incl. registry load |
| shadPS4 fork | p3n1cillin/d1reimagined-shadps4 `73ef311` | whole repo | GPL-2.0-or-later | builds on this machine with LLVM 23.1.3 | none | **Built** as separate program (reference/comparison only; not our runtime) | `--help` runs; 8/9 fork unit tests pass |
| Service stand-ins (shadNet, responder, activity host) | D1 Reimagined | `ps4/d1-server/crates/*` | GPL-2.0-or-later | build on Windows | none | **Built** as separate programs for the emulator route; not used by the native runtime | upstream unit tests (1,217 pass per crate) |
| Protocol codecs, account/character/inventory/vendor state | D1 Reimagined | `d1-bap`, `d1-responder`, `d1-mp` | GPL-2.0-or-later | answer the retail PS4 client; a native runtime does not speak that protocol | — | **Not integrated** (reference only) | — |
| Investment/vendor/activity table decoders | D1 Reimagined | `tools/charm_probe`, `d1-oracle` | GPL-2.0-or-later / GPL-3.0-or-later | need decompressed content | — | **Blocked** (Oodle) | — |
| GPU resource layouts (vertex 12 B, index 24 B, PS4 Texture2D 0x3C B) | lizardpeter/destiny-1 | `spec/D1_GPU_RESOURCES.md` | none | need decompressed content | — | **Researched, not integrated** (cannot verify yet) | — |
| Engine/loading behaviour notes (file I/O, frame pacing, render contexts) | Sunrise docs site | `projectsunrise.dev/docs/destiny-1/*` | no licence stated | descriptive, 1.29 executable | — | **Reference only** | — |
| Sunrise code | stanuwu/Sunrise `f5a4c67` | `Sunrise/src` | GPL-3.0 | Destiny 2 PC mod; no Destiny 1 code | — | **Not applicable** | — |
| Ghidra estate, eboot atlas, patches, live/replay tools | both PS4 upstreams | `ghidra/`, `capture-rig/`, `patches/`, `d1-live` … | GPL-2.0-or-later | require the executable; several Linux-only | — | **Blocked / not applicable** | — |

## Not reused, and why

* **Gameplay.** Neither upstream contains client gameplay code. The native
  character controller, collision, weapons, AI, navigation, missions and
  saves in `src/gameplay` and `src/persistence` are original implementations.
* **Mission content.** Upstream states mission scripts were server-side and
  are not recoverable from the client; D1 Reimagined's mission layer depends
  on an external, unlicensed script sidecar. Nothing to reuse.
* **Rendering, audio, platform.** No reusable upstream implementation for a
  native Windows runtime exists in any of the sources.

## Licensing note

Everything reused is facts or separate processes, so the native runtime has
taken on no GPL obligation from linked code. No licence has been chosen for
this project yet (see `SOURCE_INTEGRATION.md`).
