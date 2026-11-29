# Sprint Engineering Report

Branch `dev/native-port`. Sprint range `08ea748..b2b4506` (5 commits).
Build: `tools\build.ps1 -Config RelWithDebInfo -Test` (MSVC 19.44, CMake 4.4 +
Ninja from `.venvs\build`, Windows SDK 10.0.26100). Nothing pushed.

## A. Executive summary

* **The native executable now plays.** `platinum_banner.exe` runs a level with
  a controllable first/third-person character, collision, jumping, three
  hitscan weapons, enemies with line-of-sight AI, a four-objective mission,
  quick save/load, configurable bindings, fullscreen, and positional audio.
  All of it is original engine code on Win32 + Direct3D 12 + XAudio2,
  independent of any emulator.
* **The content is placeholder.** The level, weapon and enemy definitions in
  `data/` are original test content, labelled as such. No Destiny geometry,
  textures, audio or mission data is rendered or played, because 73.2% of the
  supplied package data is Oodle-compressed and the executable is not
  available.
* **Real data, measured.** All 166,669 audio stream entries in the current
  patch layers of the supplied packages are stored uncompressed and parse as
  size-consistent RIFF/WAVE (230 h). A 1,680,359-row entry catalogue was
  exported. The package reader now accepts an optional user-supplied
  decompression runtime; none has been supplied, so that path is untested on
  real blocks.
* **Tested end to end.** 8 ctest suites and 67 unit tests pass in
  RelWithDebInfo and Debug, including a test where the real executable,
  driven by a scripted player, completes the mission.

## B. Native runtime

| Check | Result | Evidence |
|---|---|---|
| Compiles independently of the emulator | **Yes** | MSVC, no emulator code or headers; RelWithDebInfo and Debug build clean, no warnings |
| Launches as a native Windows executable | **Yes** | `smoke_warp`, `smoke_hardware` |
| Logs | **Yes** | file + stderr + debugger; level load, events, session summary |
| Configuration | **Yes** | `%LOCALAPPDATA%\PlatinumBanner\settings.ini` (display, look, bindings), written with defaults on first run; overridable with `--user-dir` |
| Error reporting | **Yes** | fatal errors logged with non-zero exit codes; data/level errors report file and line |

Source layout (`src/`, lines incl. headers): engine 1,482 · platform 387 ·
renderer 877 · assets 1,324 · gameplay 1,876 · persistence 234 · audio 334 ·
native 1,079. Tests 1,926; tools 832.

## C. Rendering

* Backend: **Direct3D 12** only (one backend, as the brief asked).
* Working: hardware adapter with WARP fallback, flip-model swap chain with
  tearing (unlocked frame rate), depth buffer, resize, borderless fullscreen,
  RGBA8 textures with generated mip chains and anisotropic sampling,
  world-space texture mapping for level boxes, per-draw colour/texture,
  frame capture to BMP.
* Displays a 3D scene: **yes**, verified by captured frames
  (`docs/images/sprint_smoke_hardware.png`) and a non-blank-frame check on
  both WARP and an NVIDIA RTX 5060 Laptop GPU.
* Camera position is interpolated between 60 Hz simulation steps; mouse look
  applies at frame rate.
* Not done: materials beyond colour × texture, shadows, transparency, text.

## D. Assets

| Resource | Identified | Loaded |
|---|---|---|
| Package containers (2,105) | yes, all tables SHA-1 verified | yes |
| Entry classes (32) | yes; 23 labelled from lizardpeter's map, one (8:0 CRI movie) identified here | — |
| Named tags (4,878) | yes | yes |
| Wwise audio streams (8:21) | yes; 166,669/166,669 valid WAVE headers; format tag 0xFFFF; 32/44.1/48 kHz; 1–6 channels | bytes extracted; **not decoded** (codec unknown/proprietary) |
| CRI movies (8:0, 79) | magic `CRID` on readable samples | bytes only |
| Textures, meshes, shaders, materials, skeletons, maps | class identified by type/subtype | **no** — compressed (Oodle) |

Commands: `platinum_banner --packages <dir> --catalog-out entries.csv
--audio-report audio.csv`; `--package-info`, `--extract-entry`; `--oodle DLL`
for a user-supplied runtime (never bundled).

## E. Gameplay (framework; placeholder content)

| System | State | Evidence |
|---|---|---|
| Character controller (walk, sprint, crouch with head-room, jump with grace period, gravity, move-and-slide) | functional | 4 unit tests |
| Collision (box world, ray casts, line of sight, no tunnelling) | functional | 3 unit tests |
| Weapons (fire rate, magazine, reload, semi/auto, pellets, deterministic spread, hitscan, switching) | functional | 5 unit tests |
| AI (idle/chase/search/attack, line of sight, attack cadence, target selection) | functional | 2 unit tests |
| Navigation (walkable grid, jumpable ledges, A*) | functional | 1 unit test + autopilot |
| Missions (reach, defeat with cumulative kills, interact) | functional | 1 unit test |
| Level format and loader | functional | 2 unit tests incl. bundled data validity |
| World (events, death/respawn, save/restore) | functional | 4 unit tests |
| Persistence (checksummed saves, version check, atomic writes) | functional | 2 unit tests |
| Animation | **not started** | — |
| UI | **not started** (HUD in window title) | — |

Gameplay regression: `world_scripted_playthrough_completes_mission`,
`autopilot_completes_bundled_test_arena` (headless), and
`autoplay_mission_hardware` (the real executable: mission complete at 18 s
simulated, 5 kills, 0 deaths).

## F. Preservation integration

See `REUSABLE_SYSTEMS.md` for the full matrix. In short: the container
format, entry classes, named tags, decoded-size rule and Oodle call
convention were taken as **facts** from d1preservation, D1 Reimagined and
lizardpeter/destiny-1, re-verified on the supplied data, and implemented
independently. Upstream `d1-pkg`, the shadPS4 fork and the service stand-ins
are built and used only as **separate programs**. No upstream source is
linked into the runtime.

## G. Testing

Exact runs at `b2b4506` (`tools\build.ps1 -Config <cfg> -Test`):

| ctest | RelWithDebInfo | Debug | What it checks |
|---|---|---|---|
| `unit` | pass | pass | 67 unit tests (math, input, actions/bindings, config, files, procedural resources, SHA-1, package parsing, synthetic packages incl. corruption, patch chains and a synthetic codec, RIFF, collision, controller, weapons, AI, navigation, missions, levels, world, saves, autopilot, audio synthesis) |
| `smoke_warp` | pass | pass | real exe, software adapter, frame captured and non-blank |
| `smoke_hardware` | pass | pass | real exe, NVIDIA GPU, frame captured |
| `cli_rejects_unknown_argument` | pass | pass | exit code on bad input |
| `autoplay_mission_hardware` | pass | pass | real exe completes the placeholder mission |
| `audio_device` | pass | pass | XAudio2 output path, 9/9 effects queued and finished (skips without a device) |
| `validate_executable_tool` | pass | pass | 9 Python tests |
| `gamedata_catalog` | pass | pass | all 2,105 supplied packages; entry-read sample; named-tag and RIFF invariants |

Upstream suites were run in the earlier audit (`UPSTREAM_AUDIT.md`); not
re-run in this sprint.

Not tested by automation: fullscreen toggle, real mouse/keyboard/pad play by
a person, the Oodle runtime with a real DLL, third-person camera boom clamp.

## H. Roadmap parity

`NATIVE_ROADMAP_PARITY.md` has every row. Summary against D1 Reimagined:

* **Understand** — container, classes, tags, audio metadata VERIFIED
  natively; everything inside compressed entries BLOCKED.
* **Restore** — D1 Reimagined runs the *original game* (mission 1 complete,
  Tower partly) under emulation. The native runtime runs *its own engine*:
  movement, combat, AI, missions and saves are VERIFIED as frameworks on
  placeholder content; no original content or behaviour is restored natively.
* **Validate** — native runtime, rendering and gameplay regression tests
  VERIFIED.
* **Share** — reproducible build and documentation FUNCTIONAL.

## I. Blockers and known issues

Blockers:
1. **Oodle decoder** — needed for every texture, mesh, shader, material, tag
   and map. Options in `DEVELOPMENT_ROADMAP.md` (user-supplied runtime is
   wired in and waiting).
2. **Executable, `param.sfo`, system modules** — needed for the emulator
   route, executable analysis and anything derived from it
   (`EXECUTABLE_DEPENDENCY.md`).
3. **Audio codec** — the Wwise stream payloads (format 0xFFFF) are readable
   but not decodable without a codec implementation or library.

Known issues:
* Enemies do not use the navigation grid; they walk straight at their last
  sighting and can stall on cover.
* Enemies are not interpolated between simulation steps (camera is).
* HUD is the window title; no in-game text.
* Viewmodel can clip into walls at very close range.
* Only one level and one save slot per mission.
* `test_d1_draw_perf` in the emulator fork does not compile with the fork's
  own test script (upstream issue).

## J. Next five engineering tasks

1. **Decompression**: if the user supplies an Oodle runtime from software they
   own, run `gamedata_catalog` through it and verify decoded blocks against
   entry sizes; otherwise start a clean-room decoder study.
2. **First real asset**: once blocks decode, verify lizardpeter's PS4
   Texture2D header (0x3C bytes) on the supplied data and display one game
   texture in the renderer.
3. **Text and UI layer**: glyph atlas (original, generated), HUD, pause menu,
   bindings screen.
4. **Enemies on the navigation grid**, squad spacing, and interpolation of
   all moving entities.
5. **Automated upstream cross-check**: build `d1-pkg` in CI-style ctest and
   compare its estate totals with the native reader.

## Commits in this sprint

| Commit | Summary |
|---|---|
| `d11f031` | Asset pipeline: decompressor interface, audio and catalog reports |
| `784c96a` | Engine systems, gameplay framework and local saves |
| `b550ec7` | Navigation grid, autopilot test driver, cumulative kill objectives |
| `fb216d6` | Native play mode in the executable |
| `b2b4506` | Native audio (XAudio2) with procedural effects; render interpolation |

## Build and run

```powershell
git submodule update --init
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Config RelWithDebInfo -Test
build\RelWithDebInfo\bin\platinum_banner.exe
```

Click into the window to play; Esc releases the mouse. `--autoplay` lets the
scripted driver play.
