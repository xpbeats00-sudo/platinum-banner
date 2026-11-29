# Overnight Baseline

Snapshot taken 2026-11-29 at commit `08ea748` on branch `dev/native-port`,
before the sprint started. Working tree clean.

## Build and test status at baseline

| Check | Result |
|---|---|
| `tools\build.ps1 -Config RelWithDebInfo -Test` (MSVC 19.44, CMake 4.4 + Ninja from `.venvs\build`) | builds clean; **6/6 ctest pass** |
| `tools\build.ps1 -Config Debug -Test` | builds; passed when last run (before named-tag work) |
| Upstream Rust (D1 Reimagined), per crate | 16 crates build and test on Windows (1,217 pass); `d1-live`, `d1-replay`, `d1-harness` Linux-only |
| shadPS4 fork | built (`build\shadps4\shadPS4.exe`); only `--help` run |

## Inventory

### Functional (with tests)

| System | Location | Evidence |
|---|---|---|
| Logging (file + stderr + debugger, levels, counters) | `src/engine` `pb/log.h` | unit tests |
| Math (Vec3, Mat4, RH +Z-up, D3D depth) | `pb/math.h` | unit tests |
| Fixed-step clock | `pb/clock.h` | unit tests |
| Input model, radial deadzone | `pb/input.h` | unit tests |
| Fly camera (mouse/keyboard/pad) | `pb/camera.h` | unit tests |
| SHA-1, BMP writer | `pb/sha1.h`, `pb/image.h` | unit tests (incl. FIPS vectors) |
| Win32 window, raw mouse, keyboard, XInput | `src/platform` | smoke tests launch it; interactive use not hand-tested |
| D3D12 renderer: device, swap chain, depth, one lit pipeline, static meshes, resize, frame capture | `src/renderer` | WARP + hardware smoke tests with non-blank frame check |
| Tiger package reader: header, tables, SHA-1, generation chains, uncompressed entry reads, entry classes, named tags | `src/assets` | synthetic-package unit tests + real-data test over 2,105 packages |
| CLI: `--packages`, `--package-info`, `--extract-entry`, `--smoke-frames`, `--screenshot` | `src/native/main.cpp` | ctest + manual runs |
| Executable validation tool | `tools/validate_executable.py` | 9 unit tests |

### Partial

* Scene: hard-coded test scene (`src/native/scene.*`), no scene graph.
* Renderer: no textures, no materials, upload heaps only.
* Asset inspection: no decompression (73.2% of blocks unreadable), no
  persistent catalog, no audio/movie metadata.

### Missing

Configuration file, fullscreen, input bindings, resource registry, texture
pipeline, character controller, collision, weapons, AI, missions, persistence,
audio, UI, `src/networking` and `src/persistence` (empty directories).

### Broken

None known in this repository. Upstream: the shadPS4 fork's
`test_d1_draw_perf` does not compile with its own test script (missing
include path).

## Architectural problems noted

1. `main.cpp` holds CLI parsing, package commands and the game loop in one
   file (353 lines) — to be split as features land.
2. The test scene lives in the executable target, so it cannot be unit-tested.
3. No interface between simulation and rendering beyond a draw list built in
   `main`; gameplay needs a world/entity layer.
4. Renderer has a single hard-coded pipeline.

## External blockers (unchanged)

* Game executable, `param.sfo`, system modules: not acquired.
* Oodle decoder: not available.

## Tooling

No project-level Claude skills, agents or MCP configuration exist in this
repository (`.claude/` absent). Upstream repositories carry their own, which
are reference material only.
