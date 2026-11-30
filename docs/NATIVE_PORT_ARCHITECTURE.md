# Native Port Architecture

Status date: 2026-11-29 (updated at end of sprint, `b2b4506`). This describes what exists in `src/` today and the
intended shape of what does not exist yet. Sections are marked
**IMPLEMENTED**, **PARTIAL** or **PLANNED** — nothing marked PLANNED has code.

## Principles

1. **Separate native application.** `platinum_banner.exe` is a Win32 + Direct3D 12
   program built with MSVC/CMake. It does not load, embed or depend on any
   emulator. Emulator-based upstream work is a reference environment only.
2. **Original code, upstream knowledge.** Engine code in `src/` is written for
   this project. Upstream repositories live untouched in `third_party/` and are
   used as research and as separate tools (see `SOURCE_INTEGRATION.md`).
3. **Layering with one-way dependencies.** Lower layers never include headers of
   higher layers, and OS / graphics API headers never leak through public
   interfaces.
4. **Verified formats only.** `pb_assets` decodes only fields that have been
   verified against the supplied data; each has a confidence note in the header.
5. **Game data stays outside the repository.** `gamedata/` and `packages.tar.*`
   are git-ignored and opened read-only.

## Module map

```
                         platinum_banner.exe  (src/native)
     options | package_commands | app_paths | game_app (play loop) | world_view
        |            |                             |                    |
        |        pb_assets  <---------------------+-- pb_gameplay ------+
        |     (Tiger packages,                    |   (collision, controller,
        |      catalog, RIFF,                     |    combat, AI, navigation,
        |      optional Oodle loader)             |    missions, levels, world,
        |                                         |    autopilot)
        |                                         |        |
   pb_platform      pb_renderer      pb_audio     |   pb_persistence
   (Win32, raw      (D3D12)          (XAudio2) +  |   (checksummed saves)
    input, XInput,                   pb_audio_synth
    fullscreen)                                   |
        \               |               |         |
         +---------------+---------------+---------+--> pb_engine
                (log, math, camera, input model, actions/bindings,
                 config, files, clock, SHA-1, images, procedural)
```

| # | System | Location | State (end of sprint) |
|---|---|---|---|
| 1 | Platform abstraction | `src/platform` | IMPLEMENTED: window, raw mouse, keyboard, XInput, borderless fullscreen |
| 2 | Application lifecycle | `src/native` | IMPLEMENTED: CLI modes, settings, pause on focus loss, exit codes |
| 3 | Rendering backend | `src/renderer` | IMPLEMENTED: D3D12, textures + mips, world-space mapping, capture |
| 4 | Resource management | `src/renderer`, `src/assets` | PARTIAL: handle-based GPU resources; no streaming/eviction |
| 5 | Asset loading | `src/assets` | PARTIAL: containers, entries, classes, tags, RIFF metadata, language string tables, **PS4 Texture2D** (header, reference chain, untiling, BC1/3/4/5 and RGBA decoding) through the user-supplied Oodle runtime. Meshes, materials and maps not yet. |
| 6 | World streaming | — | PLANNED |
| 7 | Scene management | `pb_gameplay` `GameWorld` | IMPLEMENTED (one level at a time) |
| 8 | Character movement | `pb/character.h` | IMPLEMENTED |
| 9 | Camera | `pb/camera.h`, `world_view` | IMPLEMENTED: first/third person, interpolation |
| 10 | Animation | — | PLANNED |
| 11 | Physics and collision | `pb/collision.h` | IMPLEMENTED (boxes) |
| 12 | Weapon framework | `pb/combat.h` | IMPLEMENTED (hitscan) |
| 13 | AI framework | `pb/ai.h`, `pb/navigation.h` | IMPLEMENTED (enemies follow A* paths, jump ledges, replan when stuck) |
| 14 | Mission framework | `pb/mission.h` | IMPLEMENTED |
| 15 | Inventory | `Loadout` | PARTIAL (weapons only) |
| 16 | User interface | — | PLANNED (title-bar HUD) |
| 17 | Audio | `src/audio` | IMPLEMENTED (procedural effects) |
| 18 | Local persistence | `src/persistence`, `pb/config.h` | IMPLEMENTED |
| 19 | Input management | `pb/input.h`, `pb/actions.h` | IMPLEMENTED (rebindable) |
| 20 | Diagnostics | log, smoke/autoplay/audio tests, capture | IMPLEMENTED |

## Conventions

* **Coordinates:** right-handed, +Z up, +X forward at yaw 0. Column vectors
  (`p' = M * p`), column-major `Mat4` storage, D3D clip space with depth in
  [0, 1]. Front faces are counter-clockwise. *Tiger's own conventions have not
  been verified yet; conversion will happen at import time in `pb_assets`.*
* **Timing:** presentation is unlocked (`DXGI_PRESENT_ALLOW_TEARING` when
  available, `--vsync` to lock). Simulation advances in fixed 60 Hz steps via
  `FixedStepClock`; rendering interpolates with `alpha()`.
* **Input:** the platform layer fills a device-independent `InputState`
  (keyboard edges, raw mouse deltas, one XInput pad with radial deadzone).
  Gameplay code never sees Win32 messages.
* **Errors:** initialisation failures throw `std::runtime_error`, are logged
  and produce a non-zero exit code. No silent fallbacks except hardware→WARP
  adapter fallback, which is logged as a warning.
* **Renderer interface** exposes no D3D types so a Vulkan backend can sit
  behind the same `pb::render::Renderer` interface.

## Interfaces between systems

| Boundary | Interface | Notes |
|---|---|---|
| OS → engine | `pb::platform::Window` → `const InputState&` | one `pump()` per frame |
| engine → renderer | `FrameView` + `span<const DrawItem>` | renderer owns all GPU objects; callers hold opaque `MeshHandle`s |
| disk → engine | `pb::assets::PackageCatalog`, `PackageHeader` | read-only; no decoding of unverified structures |
| services (PLANNED) | process boundary | upstream Rust services are GPL (v2 / v2-or-later); they are to be run as separate local processes, not linked (see `SOURCE_INTEGRATION.md`) |

## Why Direct3D 12 first

The Windows SDK already on this machine provides D3D12 headers, the WARP
software adapter (deterministic CI-style smoke tests without a GPU) and the
shader compiler, so the first backend needs no third-party dependency.

## Testing strategy

* `pb_tests` — dependency-free unit tests for everything in `pb_engine` and
  `pb_assets` (synthetic package headers; no game data in the repo).
* `smoke_warp` / `smoke_hardware` — launch the real executable, render N
  frames, capture the final frame and fail if it is blank or any error was
  logged.
* `gamedata_catalog` — runs invariants against locally supplied packages;
  reports **skipped** (exit 77) when `gamedata/packages` is absent.
