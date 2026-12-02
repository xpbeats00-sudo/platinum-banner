# Platinum Banner

**Goal: the original Destiny (2014) on PC, natively.**

Platinum Banner works toward running Destiny 1 as a Windows program rather than a console game.
It is a separate project from [D1 Reimagined](https://github.com/p3n1cillin/d1reimagined-source),
which revives the game on its **PS4** build: the final PS4 executable (56578) on their shadPS4
fork, against rebuilt online services. This project builds on that work, contributes fixes back
to it, and adds what a PC version needs.

Experimental. Not a playable release, and it contains **no game files**. You need your own copy
of the game.

## Two tracks

| Track | What it is | Where |
|---|---|---|
| **PC edition of the PS4 build** (playable today) | `Destiny.exe`: one Windows program that starts the original game on D1 Reimagined's shadPS4 fork and its servers, with no emulator UI. It adds PC settings (resolution, a 120 fps target, mouse, rebindable keys), keyboard prompts and the fixes listed below. The game's code is still the PS4 build running through a compatibility layer. | `src/launcher`, `tools/pc-route`, `patches/shadps4` |
| **Native engine** (research) | `platinum_banner.exe`: this project's own Win32 + Direct3D 12 + XAudio2 engine. It reads the game's packages (Tiger containers, Oodle decompression with your own runtime) and decodes real Destiny textures at start-up. Its level, weapons and mission are placeholders, not Destiny's. | `src/engine`, `src/assets`, `src/renderer`, `src/native` |

The steps from the first track toward a native runtime are in
[docs/DEDICATED_RUNTIME_PLAN.md](docs/DEDICATED_RUNTIME_PLAN.md).

## What works (measured here, game build 56578)

- `Destiny.exe` with three starts:
  - **Play (orbit):** a level 40 Guardian at orbit, with the Director.
  - **Mission 1:** A Guardian Rises, played to the post-game screens and CONTINUE.
  - **The Tower:** one click into the Tower, with Tower North's 15 character groups placed.
- **Fixes in the shadPS4 fork, as patches** (`patches/shadps4`, applied only during the build):
  - keys that dropped while firing;
  - slow motion at high frame rates (the clock follows the engine);
  - the menu cursor under the mouse pointer;
  - keyboard labels instead of PlayStation icons;
  - a guard and fault log for the crash in the game's own crash handler.

  These are also open as draft pull requests on D1 Reimagined's fork.
- **Server-side additions:**
  - a self-advancing schedule for hand-played mission 1;
  - the post-game updates that make CONTINUE work;
  - the geared profile's missing completion flags, so the character screen draws the Guardian.

Status against D1 Reimagined's roadmap: [docs/D1R_ROADMAP_STATUS.md](docs/D1R_ROADMAP_STATUS.md).
PC route details and measurements: [docs/PC_ROUTE.md](docs/PC_ROUTE.md).

## Not working yet

- The Tower's plaza and hangar characters (vendors), and selling.
- Missions after the first: the mission scripts are not available.
- Strikes and raids, which need other players.
- The reveal cinematic's hand-off to the Tower.
- Busy fights run at 40-110 updates a second, not a steady 120.

## Building

- **Native engine and `Destiny.exe`:** `tools/build.ps1 -Config RelWithDebInfo` (Visual Studio
  2022 C++ toolset; CMake and Ninja are installed into a local venv).
- **The game runtime:** `tools/build-shadps4.ps1`. It builds the pinned D1 Reimagined shadPS4 fork
  with this project's patches applied, then reverts them.
- Setting up the game, the servers and the local network is described in
  [docs/PC_ROUTE.md](docs/PC_ROUTE.md).

## Third-party work

The upstream projects live untouched under `third_party/` as submodules: D1 Reimagined (source
and shadPS4 fork), d1preservation, Sunrise and lizardpeter/destiny-1. Each keeps its own
licence. The D1 Reimagined code and the shadPS4 fork are GPL-2.0-or-later, so the patches in
`patches/shadps4` are too. See [docs/SOURCE_INTEGRATION.md](docs/SOURCE_INTEGRATION.md).

Destiny is a trademark of Bungie. This project is not affiliated with Bungie or Sony.
