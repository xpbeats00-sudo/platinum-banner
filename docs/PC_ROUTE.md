# Running the original game on PC (the D1 Reimagined route)

Status date: 2026-11-29. This is the route behind https://d1reimagined.com/progress:
the **retail PS4 client** runs in the project's shadPS4 fork while local
stand-in services answer what the retired online services used to. It is the
only route today by which the original game actually runs on a PC.

## What upstream reports (their page, last update 2026-11-12, build 56578)

* Mission 1 "A Guardian Rises": 9 of 9 steps running, with rough edges.
* Tower: arrival and story cinematic running; walking the Tower and vendors
  "work in the lab"; reaching orbit in progress.
* Character creation works in a test run (body renders as a silhouette).
* Mission 2 launches but its objects do not load.
* 34–38 fps in busy gameplay; menus at 60.
* Their words: "The complete game is not yet playable." There is no public
  build and no release timetable.

## Result on this machine (2026-11-29, run `run5`)

**The original client boots to orbit here.** Build `56578.17.04.12.1251.evil` in the fork
(`73ef311`, built locally) with the three stand-in services as Windows programs, launched by
`tools\pc-route\Start-D1Game.ps1`. Observed in the emulator log, in order:
`bootflow:media_check` → `bootload` → `intro_screen_display` → `start` (title) →
`platform_signin` → `account_signin` (`signon: _success`) → `content_check` →
`package_registration` → `bap_signin` → `investment_signin` → `prepare_for_orbit` →
`character:signin` → `character:prologue` → `setup:orbit_loading` → `setup:orbit`.
A captured frame shows the orbit screen with the served Guardian (level 40, 385 Light) and the
"Crucible unlocked" notice. Nothing beyond orbit (destinations, missions, the Tower) has been
tried here yet. This is the emulated original client, not the native runtime.

What it took beyond upstream's documented inputs:

* The game folder needs, beside `eboot.bin` and `sce_sys\`: `sce_module\libc.prx`,
  `sce_module\libSceFios2.prx` and `sku_config.txt` (all from the owner's dump). Without the
  libraries the emulator asserts; without `sku_config.txt` the client halts itself ("failed to
  read sku config for reason (1)").
* `eboot.elf` for the activity host: made from the unencrypted `eboot.bin` by
  `tools\self_to_elf.py`; SHA-256 matches upstream's pin.
* The served manifest: `d1-pkg manifest --allow-overflow`; SHA-256 matches upstream's pin.
* The loopback adapter and lab network: `tools\pc-route\Install-D1LabNetwork.ps1` (one elevated run).
* Upstream's launcher hardcodes an old Git `openssl` path and passes certificate paths unquoted;
  `Start-D1Game.ps1` works around both without modifying the submodule.
* Two `0xe06d7363` (C++ exception) lines are logged during sign-in; the run continues.

## Playing it (PC edition of the emulated client)

Double-click **`Play Destiny.cmd`** in the repository root. It runs
`tools\pc-route\Play-Destiny.ps1`, which applies the settings in `gamedata\destiny-pc.json`
(created on first run), turns on the fork's PC keyboard-and-mouse layout, audio pacing and
stall tolerance, starts the servers and the game, and stops the servers when the game window
closes. `-WhatIf` prints what it would apply without starting anything.

| Setting | Default | Notes |
|---|---|---|
| `windowWidth` / `windowHeight` | 1920 × 1080 | window size |
| `fullscreenMode` | `Windowed` | or `Fullscreen`, `Fullscreen (Borderless)` |
| `pcKeyboardAndMouse` | true | fork's `D1_PC_LAYOUT`; a controller keeps working |
| `mouseLookSensitivity`, `mouseAimSensitivity`, `mouseInvertY` | fork defaults | |
| `frameRate` | empty | empty = the rate saved by the in-game F10 overlay; `0` = uncapped |
| `audioSync`, `carryOnAfterStall`, `showFps`, `sessionMinutes` | true, true, false, 720 | |

### Performance (measured on this machine: i7-14650HX, RTX 5060 Laptop, 1920 × 1080)

| | Before | After (launcher defaults) |
|---|---|---|
| Frame-rate target | none set, so the console's 30 fps | `frameRate` 120 (`D1_FPS`) |
| Log volume in a short session | 141,797 lines, synchronous; 114,762 were one graphics warning ("Coercing copy source layers") | 621 lines to orbit, written in the background (`quietLog`) |
| Orbit / Director menus | 30 fps | about 110-120 fps; GPU command thread 4-16% busy |

Cinematic measurements (The Speaker, activity 167, `drawStats` on):

| | 120 target | 60 target |
|---|---|---|
| Governor changes during the cinematic | 4 (120 → 60 → 103 → 93 → 83 → 40) | 1 (60 → 50) |
| Engine updates a second achieved | 45-94 | — |
| GPU command thread | average 31%, peak 81% at about 250,000 draws a second | average 19%, peak 79% |
| Seconds containing a single call over 10 ms (a first-time compile) | 17 of 361 | 14 of 389 |
| Slowest single call | 66.8 ms | 21.6 ms |

So the default target is 60. The activity server's start-up for a cinematic's schedule fell
from 150 s to 5 s with its native codec (`fastServerStart`, `D1_RSAT_NATIVE=1`), and the
cinematic still played and returned to orbit. Windows was on mains power in the Balanced mode.

How the rate behaves: the fork's governor (`d1_frame_rate.cpp`) samples once a second. Two
consecutive seconds below 97% of real time lower the rate to what the engine achieved (here
120 → 70 during the orbit load), it then climbs 20% every 30 s of steady running, and stays 10
below a rate that ran slow for 5 minutes. So a loading hitch costs frame rate for a while
afterwards. Upstream's notes put the engine at about 70 updates a second in a mission on their
PC; **gameplay has not been measured here yet**. `drawStats` (`D1_DRAW_STATS`) logs the draw
path's cost once a second for that.

### Platinum Banner changes to the emulator

The submodule stays pinned and unmodified. Our changes are patch files in `patches\shadps4\`,
applied by `tools\build-shadps4.ps1` for the duration of the build and reverted afterwards
(`-NoPatches` builds upstream's source as it is; `build\shadps4\applied-patches.txt` lists what
the current binary contains).

| Patch | What it does | Verified |
|---|---|---|
| `0001-d1-absolute-menu-cursor` | `D1_MOUSE_CURSOR_ABS=1`: the menu's circle cursor is placed where the mouse pointer is, instead of being moved by the mouse's travel (upstream), so the two cannot drift apart. The launcher also hides the Windows pointer over the game. | Cursor space measured as 1920 × 1080 (centre 960, 540). On the orbit screen three pointer positions gave circle centres within about 26 px; the residual is the game's own menu parallax. A pop-up dialog showed about 100 px in one sample. |

| `0002-d1-keyboard-prompts` | `D1_KBM_PROMPTS=1`: keyboard labels such as `[Enter]` in place of the controller button icons in the game's own prompts. The first time a language string table is looked up, each mapped icon part is re-pointed at a label held by the emulator. `D1_KBM_PROMPTS_DEBUG=1` labels every icon with its code instead. | Session `play-20261129-164…`: hooks installed, six tables relabelled (for example 146 icon parts, 49 relabelled), boot to orbit without a crash, and the news pop-up's prompt reads "[Enter] OK". |

Settings: `menuCursorFollowsPointer` (default true), `hideSystemCursor` (default true),
`menuCursorSpace` (empty = detect), `menuCursorSpeed` (only when following is off),
`keyboardPrompts` (default true), `promptIconCodes` (default false).

#### How the button prompts are stored (measured on the 56578 interface packages)

`platinum_banner --packages DIR --oodle DLL --find-string TEXT [--name-filter ps4_ui_]` searches
decoded language string tables; `--find-string @icons` lists every formatted part's code.
A prompt such as "Invite Friends" is the string `<U+E020><U+E003> Invite Friends`: the button
is one private-use character in its own part (a part with a format descriptor, one stored byte,
code point = stored byte + the part's 16-bit shift). Codes seen, with the wording that
identifies them: U+E000 cross ("Select"), U+E001 circle ("Dismiss"), U+E002 square
("Dismantle"), U+E003 triangle ("Show Choices"). The shoulder buttons and triggers follow from
one sentence in two languages: "Swap L2 and R2 with L1 and R1" is
"Trocar ‹E008› ‹E009› e ‹E007› ‹E006›", so U+E008 = L2, U+E009 = R2, U+E007 = L1, U+E006 = R1.
U+E020 (and U+E021) is the coloured backing disc drawn under the icon that follows it; the patch
removes it when that icon is relabelled (it showed as a blue box behind the label otherwise).
U+E018 is OPTIONS: the orbit prompt is `‹E018› Menu` and the screen showed the OPTIONS icon
there.
**Not established:** U+E005 ("Press … to spend point", "Leave Fireteam"), U+E010 ("Rotate"),
U+E011 ("Click … to lock"), U+E012 ("move the arrows"), U+E013 ("Toggle UI"), U+E014-E017 (a
set of four; U+E017 "Stop Emote"). They are left as icons by default.

Default labels follow the PC layout: cross `[Enter]`, circle `[Esc]`, square `[R]`, triangle
`[1]`, R1 `[C]`, L1 `[Q]`, L2 `[RMB]`, R2 `[LMB]`, Options `[I]`. Override or add in
`build\shadps4\user\input_config\d1-kbm-prompts.ini` (`E011=MMB`; an empty value keeps the
icon; printable ASCII only).

**The game moves string tables in memory.** A relabelled part's text pointer is self-relative
and points at the emulator's storage, so after a move it pointed at arbitrary memory and the
label drew as `�▯▯` (seen on "Invite Friends"). Each relabelled part therefore carries its
button's index in its shift field (the stored bytes are the label minus that shift), and a
moved part is recognised and re-pointed the next time its table is looked up (log:
"re-pointed after a move").

**Off by default since 2026-11-29 (suspected crash).** In mission 1 the emulator exited with
an access violation (exit code `0xC0000005`) 19 s after the player entered the Divide; the last
line in its log was this patch relabelling a string table that had just been reloaded there.
The patch's weakness is real whatever caused that crash: between the game moving a relabelled
table and the next lookup of it, a relabelled part's text pointer is stale, and a read through
it (for example by an interface element holding an entry from before the move) can touch
unmapped memory. The log's last lines were not flushed (background logging), so the faulting
address is not known. A safe version has to substitute the label where the game decodes a
part, not by changing the table. `keyboardPrompts` re-enables it.

Verified on screen (Director): `[Enter] Select`, `[1] Invite Friends`, `[I] Menu`,
`[Esc] Dismiss`, and the pop-up `[Enter] OK`. Known issues: a label is one fixed text per
button, so a prompt cannot tell a menu from play (cross is Enter in menus and Space in play);
inventory, vendor and in-play prompts have not been looked at; other languages' tables are
relabelled the same way but were not looked at.

In game: **F10** opens the fork's video overlay (frame rate immediately; resolution for the
next start). Keys (fork's `d1/PC-CONTROLS.md`): WASD move, mouse look, Space jump, Shift sprint,
Ctrl crouch, left/right mouse fire/aim, R reload, E interact (hold), C melee, Q grenade, F super,
1/2/wheel switch weapon, hold 3 heavy, Tab or M Ghost/Director, I character screen, Enter/Esc
confirm/back in menus. Bindings are in `build\shadps4\user\input_config\d1-pc.ini` (F8 reloads).

Verified on this machine (session `play-20261129-160117`): a launch through
`Play Destiny.cmd` reaches `setup:orbit` in a 1920 × 1080 window; the log shows the PC layout
loaded (`D1 PC layout: ...d1-pc.ini`) and the hitch detector in report-only mode. Not yet
verified: the keyboard and mouse layout in actual play, frame rates, fullscreen modes.

Everything below this section was written before that run and describes the state at the time.

## What this route needs, and where this machine stands

Run `tools\pc-route\Test-PcRouteReadiness.ps1` for the live version of this
table; it checks every input against upstream's pinned hashes and changes
nothing. Last run 2026-11-29: 9 passed, 7 failed, 1 warning.

| Requirement | Status here |
|---|---|
| Content packages, build 56578 | **Have.** 2,105 files, verified |
| shadPS4 fork (`p3n1cillin/d1reimagined-shadps4` @ `73ef311`, branch `d1`) | **Built**: `build\shadps4\shadPS4.exe` (59.8 MB) with the fork's own script and LLVM 23.1.3 clang-cl. `--help` runs. Fork unit tests: 8 pass, 1 does not compile (upstream test script omits an include path) |
| Service stand-ins as Windows executables (`shadnet-server`, `d1-responder`, `d1-activity-host`) | **Built** natively. Upstream's launcher supports this all-Windows mode, so **WSL is not required** |
| clang-cl toolchain | **Have**, project-local in `.toolchains\` (official LLVM release, SHA-256 verified) |
| Launch image `eboot.bin` (29,276,248 bytes, SHA-256 `ebee5df2…2a02`) | **Missing** - yours to supply |
| Analysis image `eboot.elf` (29,249,016 bytes, SHA-256 `672f0341…0833`) | **Missing** - yours to supply |
| `sce_sys\param.sfo` for the title | **Missing** - yours to supply |
| Console system modules (26 on firmware 10.01, or 37 on 11.00) | **Missing** - yours to supply |
| PowerShell 7 (`pwsh`) | **Missing**; upstream's launch scripts need it |
| Lab network address `10.77.0.2` (upstream's `d1-lab-net.ps1`, administrator) | **Absent** |
| Firewall rule blocking the emulator's outbound traffic (administrator) | **Absent** |
| GPU / RAM / CPU, Vulkan runtime | Fine |

Where your private inputs go (all under git-ignored `gamedata\`):

```
gamedata\CUSA00219\eboot.bin
gamedata\CUSA00219\sce_sys\param.sfo
gamedata\eboot.elf
gamedata\sys_modules\
```

No boot has been attempted, and none can be until those inputs exist.

## What "native for PC" means on this route

* The PS4 is an x86-64 machine. Under shadPS4 the game's own machine code
  already runs **directly on the PC's CPU**; nothing interprets or translates
  CPU instructions (apart from a few patched sequences). What is emulated is
  the operating-system and library surface and the graphics API (the
  console's GPU commands and shaders are translated to Vulkan).
* What already exists in the fork toward a PC experience: keyboard and mouse
  with raw mouse look and a remappable layout (`D1_PC_LAYOUT=1`), display and
  resolution settings, an experimental unlocked frame rate (upstream measures
  34-38 fps in heavy scenes, limited by per-draw cost in the emulator).
* What a *true* native port would be: rehosting or statically recompiling the
  game executable against Windows and a native renderer. That work starts
  from the executable, which is not here, and neither upstream has attempted
  it. It cannot be begun, sized or tested without that file.
* What was done here toward a PC-only setup: the emulator and all three
  services now build and run as ordinary Windows programs with a project-
  local toolchain, removing the Linux/WSL dependency from the route.

## Things you should know before going further

1. **The executable and system modules can only come from you.** They are
   obtained by dumping a console you own; upstream's procedure uses a PS4 on
   firmware 10.00/10.01 with custom firmware. I cannot supply them, will not
   download them, and cannot help obtain them from anywhere else.
2. **The route patches the game client.** Upstream's launcher applies
   executable patches, including one that makes the client accept a locally
   generated content manifest by clearing its signature check. That is a
   deliberate modification of the client's integrity checking. Your own brief
   says "do not bypass DRM or access controls"; whether these patches fall
   under that is your call to make, not mine to assume, and I have not applied
   or run any of them.
3. **Windows is the less-trodden path.** Upstream's reference box is Linux.
   Their own readiness script hard-codes the final check
   "Native Windows/WSL runtime validated" to *fail*, with the note that Windows
   guest transport and probe hooks "remain unaccepted". Expect friction.
4. **Containment matters.** Upstream insists the client must never reach
   public services; their launchers refuse to start unless they can prove
   isolation. Any run here should keep that property.

## What needs your decision or action

* **Supply** the four private inputs above from your own console.
* **Approve or perform** three machine changes: install PowerShell 7, add the
  lab address, add the outbound firewall block for the emulator.
* **Decide** on point 2 above (client patches).

## Relation to `platinum_banner.exe`

The native runtime and package reader in `src/` remain useful as an
independent inspection and verification tool for your data. They do not run
the game and are not a substitute for this route.

## Key labels, corrected 2026-11-29

The owner's screenshot of Settings > Button Layout named the four shoulder icons: Shoot is U+E006
(R2), Aim Down Sights U+E007 (L2), Grenade U+E008 (L1), Melee U+E009 (R1). Patch 0002 had them the
other way round. Now: E006 LMB, E007 RMB, E008 Q, E009 C; seen on the character screen (tabs
"[Q]" and "[C]", "[RMB] Show Damage Types"). `Destiny.exe` > Settings writes
`user\input_config\d1-kbm-prompts.ini` so the labels follow the chosen keys.

Still wrong or missing: the tab labels wrap onto two lines (the game gives the icon one glyph's
width); cross is labelled Enter everywhere, so the layout screen says "[Enter] Jump"; L2 and R2
have no key in menus (the right mouse button is circle there); sticks, d-pad, L3/R3 and the
touchpad keep their icons; the CONTINUE hold button and the controller diagrams are graphics, not
text, and are untouched.

## Keys dropped around mouse clicks (patch 0003, 2026-11-29)

Report: moving and shooting together did not work; a key had to be pressed again. Cause, seen with
`tools\pc-route\Test-KeysWhileFiring.ps1 -OldBehaviour`: after a mouse click the runtime's overlay
layer (ImGui) reported that it wanted the keyboard, and the window code then kept the next key
presses from the game (4 of 4 keys logged "kept from the game"). Releases were never kept, so a key
looked stuck until pressed again. Patch `0003-d1-keys-through-overlay.patch`: with the PC layout,
key and mouse presses pass to the game unless the F10 Video panel is open or an overlay is taking
text. Same test, patched: 4 of 4 "passed to the game". `D1_OVERLAY_KEYS=1` restores the old
behaviour. Not yet confirmed by the owner in a fight.

## Slow motion at high frame-rate targets (patch 0004, 2026-11-29)

The game's clock ticks at the held rate. When the engine takes fewer ticks than that, game time
runs slow by the same ratio: slow motion. The fork's guard looks once a second, needs two slow
seconds, steps down, and climbs a fifth every 30 s; from a 120 target the owner's fights went
120 -> 70 -> 40 -> 30 with seconds of slow motion at each step.

Patch `0004-d1-fast-rate-guard.patch` (`D1_FPS_FAST_GUARD=1`, `D1_FPS_FLOOR=N`; launcher settings
`smoothFrameRate`, `minimumFrameRate`, default on and 20): samples four times a second, lowers the
rate to 96% of what the engine achieved after about half a second, ignores stalls, and tries an
eighth higher after 8 s at real time. It logs how far game time fell behind.

Measured with `Measure-Performance.ps1` (mission 1's opening, 170 s, 120 target): game time fell
0.41-0.86 s behind in each 30 s of play (1.4-2.9%), with the rate moving between 28 and 64.
The old guard was not measured the same way (it has no such log line).

What this does not change is how many updates the PC achieves. In that scene the engine held
28-64 a second while the graphics card was at 22-29% load, the GPU command thread at 52-56% of a
core (peak 100%) and the four game job threads at about 9% each. Tried and without a measurable
effect in one run each: a 1 ms Windows timer for the process (the option's log line was not seen,
so it may not have applied; the patch was removed) and keeping the process on the performance
cores (28-64 against 32-64). Reading: the game and the GPU command thread take turns within a
frame, so neither is saturated but their times add up; raising the rate means making the draw
path cheaper. Upstream reports 34-38 fps in busy gameplay.

## The rate chase, and the clock that follows the engine (patch 0005, 2026-11-29)

The owner still saw the Guardian move at "half speed". Their live session showed both guards'
flaw: "50 ran at 38; 36 ran at 32; 30 ran at 28; 26 ran at 22; 21 ran at 18" and the game held
at the new floor of 20 with the GPU command thread only 31-35% in draw calls. The engine takes
10-15% fewer ticks than whatever rate is held, so lowering the rate to what was achieved never
catches up; it only lowers the frame rate, down to the floor, with the game still slow.

Patch `0005-d1-clock-follows-engine.patch` (`D1_FPS_FAST_GUARD=2`, the launcher's default with
`smoothFrameRate`): the pacing keeps the setting, and the clock's tick length and ticks a second
are set from the ticks taken in the last second. **Compiles; not linked, not run:** the game was
open. Unknown until it runs: whether the engine accepts a clock that differs from its pacing.

`tools/pc-route/measure_speed.py` reads the Guardian's position with upstream's read-only reader
and prints metres a second beside the held rate, to check movement speed directly.

### Patch 0005 run (2026-11-29, after the game was closed)

* Benchmark (`Measure-Performance.ps1 -RuntimeExtra D1_FPS=120`, mission 1's opening, 170 s):
  the clock followed the engine between 41 and 110 ticks a second (with the earlier guards the
  held rate moved between 28 and 64 in the same scene), game time within -0.46 to +0.58 s of
  real time in each 30 s, the GPU command thread at 87% of a core, no crash.
* The Tower (session `speed-t1`, 120 target): the clock sat at 29-51; walking forward measured
  4.70-5.17 m/s over six seconds (`measure_speed.py`), backward 4.2-4.3 m/s.
* Control at a fixed 30 (session `speed-t2`, upstream's guard): 5.02 m/s in the first walking
  second; the later seconds were faster (6-8.5 m/s) because the Guardian was being moved by hand
  as well, so only that one sample is comparable.
* Tab marks: "Q" and "C" on one line; "[Esc] Dismiss" and "[RMB] Show Damage Types" keep their
  brackets (bare form only for U+E008 / U+E009 when the string is that one part).
* Still open on the character screen: the Guardian's model does not appear there (a loading
  spinner stays in its place), at orbit and in the Tower.
