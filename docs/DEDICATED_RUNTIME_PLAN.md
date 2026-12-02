# Dedicated Destiny runtime (option 2) — plan

Status date: 2026-11-29. **R1 is built in part** (see "R1 as built" at the end); the other stages are not. It sizes the work from
measurements taken on this machine and orders it so every stage ends in something playable.

## What it is, and is not

A single Windows program, `Destiny.exe`, that starts the original PS4 client (build 56578, the
user's own dump) with no visible emulator, scripts or setup. Underneath it is the D1 Reimagined
shadPS4 fork's code, narrowed to this one title, plus the stand-in services.

It is **not** a recompilation of the game into a Windows program and it does not change how the
game's code runs: the client's x86-64 code already executes directly on the PC's CPU; the runtime
supplies the PS4 operating-system functions it calls and translates its graphics commands to
Vulkan. Expect the same frame rates as the emulator route (upstream: 34-38 fps in busy scenes)
until the performance stage. The online services stay stand-ins; the game cannot run without them.

Licence: the fork and the services are GPL-2.0-or-later. A combined `Destiny.exe` is a GPL work.
That is fine for private use; distributing it would mean distributing its source under the GPL,
and never any game data.

## Measurements (session `play-20261129-160117`, boot to orbit)

| Fact | Value |
|---|---|
| PS4 modules the client loaded | 4: its own `libc.prx` and `libSceFios2.prx`, plus `libSceLibcInternal.sprx`, `libSceRtc.sprx` |
| System modules supplied / used so far | 37 / 2 (others may load later, e.g. audio codecs, fonts, video) |
| Emulator subsystems that logged anything | about 30 (file system, memory, threads, net, HTTP, SSL, NP*, pad, audio out, video out, voice, PlayGo, trophies, app content) |
| Stubbed PS4 functions actually called | 19 distinct |
| Fork source | 162k lines in `core` (136k of it in 49 library folders), 29k `video_core`, 34k `shader_recompiler`, 7k `imgui` |

Reading: the game exercises most of the emulator's kernel, graphics and network layers, and a
minority of its library folders. Stripping unused libraries reduces size, not cost. The work that
changes the experience is packaging, networking and the draw path.

## Stages

Each stage is usable on its own; later stages do not block earlier ones.

| # | Stage | Result | Depends on | Rough size |
|---|---|---|---|---|
| R1 | **Native launcher** — a small Win32 program replacing `Play Destiny.cmd` + PowerShell: checks inputs and containment, starts and supervises the servers and the game, shows a splash and readable error dialogs, shuts everything down on exit | one `Destiny.exe` to double-click; no PowerShell 7 needed | nothing | days |
| R2 | **Title build of the fork** — our own branch (the submodule pin stays untouched): fixed game folder, title defaults compiled in (the settings `Play-Destiny.ps1` writes today), the lab patch file embedded, emulator game list / big-picture UI removed, window title and icon | no emulator UI or config editing | R1 | 1-2 weeks |
| R3 | **In-process network** — route the client's sockets to the stand-in services inside the process instead of through Windows' network stack | no loopback adapter, no hosts-file edits, no firewall rule, no administrator step; www.bungie.net works again in the browser | R2; needs study of the fork's `Lib.Net` and the three services (Rust) | 2-4 weeks, uncertain |
| R4 | **Services embedded** — build the Rust services as libraries linked into the runtime (or keep them as supervised child processes if linking proves costly) | one process | R3 | 1-2 weeks |
| R5 | **Trim** — drop library folders the title never loads, after logging a full play session to see which are used | smaller binary | R2 | days |
| R6 | **Performance** — measure with the fork's `D1_DRAW_STATS`, ship a warmed pipeline cache, then work on the single-threaded draw path | higher frame rate where the GPU thread is the limit | R2 | open-ended |

## Risks

* **R3 is the uncertain one.** The client rejects a loopback-only transport (upstream's reason
  for the lab adapter), so the in-process route has to present a believable non-loopback address
  to the game while never opening a real socket. If that fails, the fallback is to keep the
  adapter and reduce the setup to the one elevated step that exists today.
* **Upstream moves.** D1 Reimagined is under active development; a private branch has to be
  rebased. Keep our changes small and separate from theirs.
* **Coverage.** Only boot-to-orbit has been run here. Missions, the Tower and long sessions may
  touch subsystems not seen yet; R5 must wait for that evidence.
* **The client patches** (null guards, unsigned-manifest acceptance) remain required and remain
  upstream's, applied in memory only.

## First step

R1, because it removes the PowerShell dependency and gives every later stage a place to live.
Acceptance: double-clicking `Destiny.exe` reaches `setup:orbit` with the same checks
`Start-D1ContainedBoot.ps1` enforces, and closing the game window stops every process it started.

## R1 as built (2026-11-29)

`Destiny.exe` (source `src/launcher/destiny_main.cpp`, built by `tools/build.ps1`, copied to the
project folder, git-ignored). Seen on this machine:

* start window with two choices (orbit; mission 1), `--orbit` / `--mission1` to skip it;
* readable dialogs for: runtime not built, game data missing, already running, lab network off
  (hosts redirects checked against upstream's list), and a failed start (last log lines);
* no console windows; the game window appeared 15 s after the click and is titled "Destiny";
* closing the game ended the launcher with code 0 and left no process; cancelling during
  start-up ended the servers and the script (job object, kill on close).

Not done, so the stage's acceptance is only partly met: the start-up is still performed by
`Play-Destiny.ps1` and upstream's PowerShell scripts as a hidden child, so PowerShell 7 is still
needed. The error dialogs were exercised only for the cancel and normal paths, not each message.

### Settings (2026-11-29)

`Destiny.exe` > Settings (`src/launcher/destiny_settings.cpp`, `bindings.cpp`): resolution, window
mode, frame rate target (default now 120), frame rate display, rendering fixes, mouse look and aim
sensitivity, inverted look, keyboard labels, and one key for each of 16 actions. It shows this PC's
processor, graphics adapters and display. Saved to `gamedata\destiny-pc.json` and
`build\shadps4\user\input_config\d1-pc.ini`; both apply at the next start.

Seen: a key was captured and saved (melee to V); a key already in use swapped with the action
that had it; F10 was refused; the files held the new values. Not yet seen: the changed keys
working in the game. The 120 target is a target: measured here, menus hold 110-120, a cinematic
ran 45-94 engine updates a second and the Breach fights 28-58, and the fork's governor lowers the
target when the engine falls behind. The game draws on the RTX 5060, not the integrated adapter
(emulator log, `GPU_Model`).
