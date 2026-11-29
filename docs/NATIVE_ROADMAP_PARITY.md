# Native Roadmap Parity

Status date: 2026-11-29. Compares D1 Reimagined's progress — the original PS4
client running **under emulation** with local services — against this
project's **native Windows runtime**. Emulator results are never counted as
native results.

Sources: https://d1reimagined.com/roadmap (four areas, each with a one-word
status and no sub-items), D1 Reimagined `docs/STATUS.md` at `834bbbb` (the
detailed route table), and this repository's tests.

Native statuses: NOT STARTED · RESEARCHED · IMPLEMENTED · PARTIALLY FUNCTIONAL
· FUNCTIONAL · VERIFIED · BLOCKED. "VERIFIED" requires an automated test or a
recorded measurement on real data.

## How the native runtime relates to the original game

The native runtime is original engine code. Destiny-specific behaviour and
content can only enter it from the user's own game data once that data can be
decoded (blocked on Oodle), or from documented, verified format knowledge.
Generic systems built now — controller, collision, weapons, AI, missions,
saves — are engine frameworks driven by placeholder data that is labelled as
such. They are not recreations of Destiny's content and are not claimed to
match it.

## Understand

| Feature | Reference status | Native status | Evidence | Remaining work |
|---|---|---|---|---|
| Package container format | documented (01.29) and used | **VERIFIED** | `gamedata_catalog`: 2,105/2,105 tables; 964,151 blocks | — |
| Entry classes (type/subtype) | partly documented upstream | **VERIFIED** | 32 classes over 6,558,338 entries; Wwise streams RIFF 37,207/37,207 | name remaining classes |
| Named tags | documented | **VERIFIED** | 4,878 tags; 4,846 own-package | — |
| Resource formats inside entries (textures, meshes, shaders) | documented by lizardpeter on samples | RESEARCHED / **BLOCKED** | audits in `research/upstream-comparison/` | needs Oodle |
| Audio entry metadata | — | see Validate (this sprint) | | |
| World structures, character systems, mission behaviour | partly observed in the running client | RESEARCHED | upstream notes; nothing decodable natively | needs Oodle and/or executable |
| Executable architecture | analysed (01.29), partial (56578) | **BLOCKED** | `EXECUTABLE_DEPENDENCY.md` | executable not acquired |

## Restore

| Feature | Reference status (emulated client) | Native status | Evidence | Remaining work |
|---|---|---|---|---|
| Boot / sign-on / character select | Verified | NOT STARTED (no native front end) | — | UI layer; no original UI data decodable |
| Native window, lifecycle, resize | n/a | **VERIFIED** | smoke tests | fullscreen (this sprint) |
| Rendering backend (D3D12) | n/a (emulator uses Vulkan) | **VERIFIED** | WARP + hardware smoke tests, frame capture | textures (this sprint), materials |
| Character creation | Verified (lab) | NOT STARTED | — | depends on content decoding |
| Character movement | runs in client | see this sprint | | |
| Mission loading / progression | A Guardian Rises: verified in halves | NOT STARTED → framework this sprint | | real mission data is server-side scripts; not recoverable natively |
| Enemy behaviour | runs in client | framework this sprint | | |
| Weapons | runs in client | framework this sprint | | |
| Inventory / equipment / vendors | Partial (server-applied) | NOT STARTED → persistence this sprint | | |
| Tower | 2 of 5 steps | NOT STARTED | — | needs world data |
| Orbit transitions | in progress | NOT STARTED | — | |

## Validate

| Feature | Reference status | Native status | Evidence | Remaining work |
|---|---|---|---|---|
| Package integrity checks | `d1-pkg verify` | **VERIFIED** | `gamedata_catalog`; upstream cross-run agrees | automated cross-check ctest |
| Native runtime tests | n/a | **VERIFIED** | `unit`, `smoke_*`, CLI test | extend per system |
| Rendering tests | n/a | **VERIFIED** | non-blank frame check on WARP and GPU | golden images |
| Executable validation | registry hashes | IMPLEMENTED | `validate_executable_tool` (9 cases) | no executable to validate |
| Gameplay regression tests | lab replays | see this sprint | | |

## Share

| Feature | Reference status | Native status | Evidence | Remaining work |
|---|---|---|---|---|
| Build instructions | per repo | **FUNCTIONAL** | `tools\build.ps1` reproduces the build from a clean clone + submodules | CMake presets |
| Architecture / progress docs | dev blogs, notes | **FUNCTIONAL** | `docs/` | kept current per milestone |
| Known issues | STATUS.md | PARTIALLY FUNCTIONAL | `PROGRESS_REPORT.md` | dedicated list |

Rows marked "this sprint" are updated in `SEVEN_HOUR_ENGINEERING_REPORT.md`
with their final status and evidence.
