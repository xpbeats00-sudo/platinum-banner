# Native Roadmap Parity

Status date: 2026-11-29, end of sprint (commit `b2b4506`). Compares D1
Reimagined's progress — the original PS4 client running **under emulation**
with local services — against this project's **native Windows runtime**.
Emulator results are never counted as native results.

Sources: https://d1reimagined.com/roadmap (four areas, each with a one-word
status and no sub-items), D1 Reimagined `docs/STATUS.md` at `834bbbb`, and this
repository's tests.

Native statuses: NOT STARTED · RESEARCHED · IMPLEMENTED · PARTIALLY FUNCTIONAL
· FUNCTIONAL · VERIFIED · BLOCKED. VERIFIED requires an automated test or a
recorded measurement on real data.

## How the native runtime relates to the original game

The native runtime is original engine code. Destiny-specific content can only
enter it from the user's own game data once that data can be decoded (blocked
on Oodle) or from verified format knowledge. The gameplay systems below are
engine frameworks running **placeholder** data (`data/`, labelled as such);
they are not recreations of Destiny's content and are not claimed to match
it. A "VERIFIED" gameplay row therefore means "the framework works", not "the
original game's behaviour is restored".

## Understand

| Feature | Reference status | Native status | Evidence | Remaining work |
|---|---|---|---|---|
| Package container format | documented (01.29), used | **VERIFIED** | `gamedata_catalog`: 2,105/2,105 tables | — |
| Entry classes (type/subtype) | partly documented upstream | **VERIFIED** | 32 classes, 6,558,338 entries | name unlabelled classes (0:0, 3:1, 32:11/12/18) |
| Named tags | documented | **VERIFIED** | 4,878 tags | — |
| Audio entries | — | **VERIFIED (metadata)** | 166,669/166,669 newest-layer streams are valid RIFF/WAVE, all format tag 0xFFFF; 230 h | codec: not decodable yet |
| Entry catalogue | — | **VERIFIED** | 1,680,359 entries from 813 newest-layer packages exported | reference graph |
| Textures, meshes, shaders, materials, skeletons | documented by lizardpeter on samples | **BLOCKED** | 73.2% of blocks compressed | Oodle decoder |
| World structures, character systems, mission behaviour | observed in the running client | RESEARCHED | upstream notes only | needs Oodle and/or executable |
| Executable architecture | analysed (01.29), partial (56578) | **BLOCKED** | `EXECUTABLE_DEPENDENCY.md` | executable not acquired |

## Restore

| Feature | Reference status (emulated client) | Native status | Evidence | Remaining work |
|---|---|---|---|---|
| Native window, lifecycle, resize, fullscreen | n/a | **VERIFIED** (launch, resize path) / IMPLEMENTED (fullscreen) | smoke tests; fullscreen not exercised by a test | hand test fullscreen |
| Rendering backend (D3D12): textures, mips, world-space mapping, depth, capture | n/a (emulator uses Vulkan) | **VERIFIED** | WARP + hardware smoke tests with frame capture | materials, shadows |
| Input: keyboard, mouse, Xbox pad, configurable bindings | n/a | **VERIFIED** (logic) / IMPLEMENTED (devices) | action/binding unit tests; no hand test with a pad | hand test |
| Character movement (walk, sprint, crouch, jump, gravity, collision) | runs in client | **VERIFIED** (framework) | 4 controller tests, collision tests | animation |
| Camera (first/third person, collision-aware boom, interpolation) | runs in client | IMPLEMENTED | captured frames | test for boom clamp |
| Weapons (hitscan, spread, fire rate, magazine, reload, switching) | runs in client | **VERIFIED** (framework) | 5 weapon/loadout tests | projectiles, ammo pickups |
| Enemy behaviour (idle/chase/search/attack, line of sight, target selection) | runs in client | **VERIFIED** (framework) | 2 AI tests | navigation for enemies, squads |
| Navigation (walkable grid, ledges, A*) | n/a | **VERIFIED** | navgrid test; autopilot | enemies do not use it yet |
| Mission loading / progression (reach, defeat, interact) | A Guardian Rises verified in halves | **VERIFIED** (framework) | mission test; `autoplay_mission_hardware` completes the placeholder mission in the real executable | real mission data is server-side; not recoverable natively |
| Inventory / equipment | partial (server-applied) | PARTIALLY FUNCTIONAL | loadout of 3 weapons, saved ammo | items, equipment slots |
| Local persistence (saves, settings) | server stores | **VERIFIED** | save round-trip, tamper and world-restore tests; settings round-trip | multiple slots, UI |
| Audio | runs in client | **VERIFIED** (output path) | `audio_device` test on hardware; synth tests | game audio codec |
| Character creation, Tower, orbit, vendors | verified / partial in client | NOT STARTED | — | need decoded content and UI |
| User interface | runs in client | NOT STARTED (title-bar HUD only) | — | text rendering, menus |

## Validate

| Feature | Reference status | Native status | Evidence | Remaining work |
|---|---|---|---|---|
| Package integrity checks | `d1-pkg verify` | **VERIFIED** | `gamedata_catalog` | automated upstream cross-check |
| Native runtime tests | n/a | **VERIFIED** | 8 ctest suites, 67 unit tests | — |
| Rendering tests | n/a | **VERIFIED** | non-blank frame on WARP and GPU | golden-image comparison |
| Gameplay regression tests | lab replays | **VERIFIED** | headless autopilot test; executable autoplay test | more levels |
| Executable validation | registry hashes | IMPLEMENTED | 9 tool tests | no executable to validate |

## Share

| Feature | Reference status | Native status | Evidence | Remaining work |
|---|---|---|---|---|
| Reproducible build | per repo | **FUNCTIONAL** | `tools\build.ps1 -Test` from a clean clone + submodules | CMake presets |
| Architecture, progress, reports | dev blogs, notes | **FUNCTIONAL** | `docs/` | diagrams |
| Known issues | STATUS.md | FUNCTIONAL | `SEVEN_HOUR_ENGINEERING_REPORT.md` §I | — |
