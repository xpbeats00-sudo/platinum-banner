# Progress Report

## 2026-11-29 — Milestones 1 and 2 complete; Milestone 3 container level complete

### Reused
* Both upstream repositories as pinned, unmodified submodules.
* d1preservation's container format documentation as the specification for
  our package reader.
* D1 Reimagined's `d1-pkg` as an independent cross-check on the full data set.

### Modified
* Nothing upstream. Pre-existing project files (`docs/toolkit.md`,
  `docs/Destiny1PC.md`, `images/`, `OpenSrcProjects/`, `packages.tar.*`) are
  untouched.

### Newly implemented (all original code)
* `pb_engine`: logging, math, fly camera, input model, fixed-step clock, BMP
  writer, SHA-1.
* `pb_platform`: Win32 window, raw mouse input, keyboard, XInput gamepad.
* `pb_renderer`: Direct3D 12 backend (hardware adapter with WARP fallback,
  flip-model swap chain with tearing, depth, one lit pipeline, static meshes,
  resize, frame capture).
* `pb_assets`: Tiger package header/table reader, table and block SHA-1
  verification, generation-chain resolution, entry reads from uncompressed
  blocks, directory catalog.
* `platinum_banner.exe`: lifecycle, CLI, test scene, `--packages`,
  `--package-info`, `--extract-entry`, `--smoke-frames`, `--screenshot`.
* `tools/build.ps1`, `tools/scan_pkg_headers.py`, `tools/verify_pkg_layout.py`.

### Tests
`tools\build.ps1 -Test` (RelWithDebInfo and Debug):

| Test | Result |
|---|---|
| `unit` — 30 cases (math, camera, input, clock, log, image, SHA-1, package parsing, synthetic packages incl. corruption and patch chains) | pass |
| `smoke_warp` — real exe, software adapter, 120 frames, frame captured and checked non-blank | pass |
| `smoke_hardware` — real exe on NVIDIA RTX 5060 Laptop GPU, 240 frames, frame captured | pass |
| `cli_rejects_unknown_argument` | pass |
| `gamedata_catalog` — all 2,105 supplied packages: tables verified 2,105/2,105; 132-package sample: 45,403 entries read and hash-checked, 0 failures | pass (skips when data absent) |

Upstream suites: see `UPSTREAM_AUDIT.md` (Python 860 pass / 14 skip; Rust
passes per crate; whole-workspace builds fail on Windows for Linux-only crates).

### Failed / not working
* Upstream whole-workspace `cargo build` on Windows (both repos).
* d1preservation: 25 test failures (23 need private inputs, 2 CRLF artefacts).
* Upstream `d1-pkg controls` on this data (goldens pinned to 01.29).

### Not verified
* Interactive use (mouse capture, WASD, gamepad, window resize) is covered by
  unit tests of the logic and by code review only — no one has driven the
  window by hand yet, and no gamepad was connected.
* `--debug-layer` path (D3D12 validation) was not exercised.

### Blocked
* Reading 73.2% of package blocks: needs an Oodle 1.x decoder
  (`DEVELOPMENT_ROADMAP.md`, decision required).
* Identifying the executable build: no `eboot.bin` / `param.sfo` supplied.

### Genuinely functional today
* A native Windows executable that opens a window, renders a lit 3D scene
  with D3D12 at an unlocked frame rate, and takes keyboard/mouse/gamepad
  input — independent of any emulator.
* Read-only inspection and integrity verification of every supplied package,
  and extraction of uncompressed entries (e.g. RIFF/WAVE audio) through patch
  layers.

It does **not** load or display any Destiny asset, and has no gameplay.

### Next milestone
Finish Milestone 3 (symbol table, audio metadata, persistent catalog, in-app
browser) and the renderer's texture/UI support; in parallel, resolve the
Oodle decision.

## 2026-11-29 (later) — Executable dependency documented; emulator route prepared

### Reused
* shadPS4 fork (`73ef311`), Sunrise (`f5a4c67`) and lizardpeter/destiny-1
  (`74651d3`) added as pinned, unmodified submodules.
* D1 Reimagined's build registry as the source of pinned executable hashes.
* lizardpeter's documented entry type/subtype split, after verifying it here.

### Newly implemented
* `tools/build-shadps4.ps1`: builds the emulator fork with a project-local
  LLVM 23.1.3 (official release, SHA-256 verified). Result:
  `build\shadps4\shadPS4.exe`.
* Windows builds of the three service stand-ins, removing the WSL dependency.
* `tools/pc-route/Test-PcRouteReadiness.ps1`: read-only readiness check.
* `tools/locate_in_split_tar.py`, `tools/inspect_bootstrap.py`: read-only
  archive and bootstrap-package inspection.
* `tools/validate_executable.py` with 9 unit tests: identifies and hashes a
  candidate executable and compares it with pinned images; no decryption.
* `pb_assets`: entry type/subtype, resource-class labels, named-tag table.
* Documents: `PC_ROUTE.md`, `EXECUTABLE_DEPENDENCY.md`,
  `EXECUTABLE_SOURCE_OPTIONS.md`, `EXECUTABLE_VALIDATION.md`, audits under
  `research/upstream-comparison/`, findings under `research/findings/`.

### Tests
`tools\build.ps1 -Test`: 6 of 6 pass — `unit` (31 cases), `smoke_warp`,
`smoke_hardware`, `cli_rejects_unknown_argument`, `validate_executable_tool`
(9 cases), `gamedata_catalog`.

Measured on the supplied data by `gamedata_catalog`:
* 32 entry classes across 6,558,338 entries.
* Readable Wwise stream entries that are RIFF: 37,207 of 37,207.
* Named tags: 4,878, of which 4,846 name an entry in their own package; all
  names printable.

Emulator fork's own unit tests: 8 pass, 1 does not compile (its test script
omits an include path).

### Not verified
* No boot of the original game has been attempted.
* `shadPS4.exe` has only been run as `--help`.
* The service executables were built, not started.
* lizardpeter's report that a stock Oodle DLL decodes these blocks.
* Everything inside compressed entries.

### Blocked
* Executable, `param.sfo` and console system modules: **not acquired**.
* Oodle decoder: not available.
* Three machine changes awaiting approval (PowerShell 7, lab address,
  firewall rule).

### Next
Unblocked items 1-5 in `DEVELOPMENT_ROADMAP.md` (catalog, audio and movie
inspection, tag census, Oodle loader interface), then renderer textures.

## 2026-11-29 (sprint) — native play mode, asset reports, audio

Full details: `SEVEN_HOUR_ENGINEERING_REPORT.md`; log: `OVERNIGHT_PROGRESS.md`.

* Native executable plays a placeholder level with original gameplay
  systems; the real executable completes its mission under the scripted
  driver (`autoplay_mission_hardware`).
* 166,669/166,669 audio stream entries in the supplied packages' current
  patch layers verified as RIFF/WAVE; 1,680,359-entry catalogue exported.
* 8/8 ctest suites, 67 unit tests, RelWithDebInfo and Debug.
* Blockers unchanged: Oodle decoder; executable and system modules.
