# Roadmap: D1 Reimagined's progress page, and where this machine stands

The plan of record for getting the original game playable is D1 Reimagined's own progress page
(https://d1reimagined.com/progress, last development update 12 November 2026, build 56578).
This file tracks each of its items against what has been **seen on this machine**. "Upstream"
is what their page claims; "Here" is only what this project has observed, with the evidence.
Nothing in the "Here" column is copied from their claims.

Machine: i7-14650HX, RTX 5060 Laptop, Windows 11. Emulator: fork `73ef311` + Platinum Banner
patches 0001 (menu cursor) and 0002 (keyboard prompts). Services: D1 Reimagined `834bbbb`,
built for Windows. Launchers: `Play Destiny.cmd` (geared Guardian at orbit) and
`Play A Guardian Rises.cmd` (new Guardian, mission 1).

## Mission 1 — A Guardian Rises (upstream: 9 of 9 steps running, with rough edges)

Served here by `Play-Destiny.ps1 -Session guardian-rises`: the new unarmed Guardian and the step
schedule `agr-steps-divide-waves.txt` from upstream's fixtures (no mission scripts needed).

| Step | Upstream | Here |
|---|---|---|
| The Ghost revives you | Running | **Seen (server log):** the client entered the mission and reported both opening cinematics starting and ending (incidents 2681, 891); session `agr-1`, 2026-11-29. Not watched frame by frame. |
| Enter the Wall | Running | **Played by the owner (session `agr-1`):** the client reported the Wall trigger (`0x992bb471/0x1d/30`), the server served the Breach and the client entered slice set 24. |
| Find a weapon | Running | **Played, after one stall.** The schedule arms the "lights" trigger 35 s after the dark room is entered (a stand-in for the Ghost's dialogue). The player was already past that spot, so the client never reported entering it and the step waited (its fallback is 900 s). Walking back and forward again made the client report trigger `0xfc0e45a3/0x1d/120`; the lights and the following steps then ran. A trigger reported early (34) was remembered and used later. |
| Grab the rifle | Running | **Played:** trigger 35 reported; the responder logged the loot claim (601) and granted and equipped the Khvostov. |
| Fight through the Wall | Running | **Played in part:** the nine wave triggers were armed; the client reported waves 108, 110, 111 and 112 as the player advanced and the server placed each wave. Frame-rate governor in the fight: 60 → 50 → 40. |
| Fight through the Fallen | Running | **Reached twice; the emulator crashed both times on entering the Divide** (slice set 96, step 26 of 36): session `agr-1` after 19 s with keyboard prompts on, session `agr-2` after 4 s with them off ("Unhandled Exception code 0xc0000005 at 0x57ed3c0", game job thread; draws had risen from about 24,000 to 230,000 a second). So the prompt patch is not the cause. Both sessions ran at a 60 fps target with the fork's optional render fixes on; upstream's runs pass this point at 30 Hz without them. Untested: 30 fps, render fixes off. |
| Find the ship | Running | not yet played |
| Clear out the Fallen | Running | not yet played |
| Mission complete | Running | not yet played. Upstream's post-game screens are pushed by their unattended tooling (`postgame5.sh`), which this launcher does not run. |

Performance in that session (60 fps target, 13.5 minutes): the fork's governor went 60 → 50 →
30 ("50 ran at 40 ticks/s", "40 ran at 28 ticks/s"); the client logged 16 gaps of 200-862 ms
between network updates; the activity server logged no slow frames. The draw-cost meter was
off, so what limits the engine in the Breach fights is not yet measured.

Risks noted in that session's server log, not yet hit: "squad evidence invalidated: unicorn:
READ_UNMAPPED" (the host could not decode one squad report). The last fight's step waits for
its squads to be cleared and holds rather than timing out, so if that evidence stays invalid
"Clear out the Fallen" may not complete.

**Played to the end by the owner, 2026-11-29 (session `play-20261129-202451`, started from
`Destiny.exe`, keyboard prompts on, 120 fps target):** the Divide was passed without the crash
of sessions `agr-1` and `agr-2`, and the companion made every push and each was taken: the Divide
20:30:48, Dock 13 20:32:04, last squads zero 20:33:04, outro over 20:35:13, completed profile,
scoreboard, phase 7 at 20:36:01. The owner's screenshot shows the ACTIVITY REWARDS screen (50
kills, 15 precision kills, 2 deaths, CONTINUE). Not yet seen here: CONTINUE held, the reveal
cinematic, the Tower. The Divide crash is therefore intermittent, not fixed: two of three runs.

Changes for a hand-played run, 2026-11-29 (session `agr-2`; upstream's files are not modified):

* **The lights step no longer waits for the player.** The launcher serves a staged copy of the
  schedule in which that trigger's fallback is 25 s instead of 900 s. Seen in the server log:
  "OnTrigger { ... index: 120, timeout: 25s }", 36 steps loaded, the client entered the mission.
* **The end of the mission is pushed for a person, not only for the unattended route.**
  `tools/pc-route/Watch-GuardianRises.ps1` reads the activity server's log and makes the pushes of
  upstream's `postgame5.sh` at the same moments (XP 0 at the Divide, XP 900 at Dock 13; after the
  outro the completed profile with the Arcadia, then the scoreboard and phase 7). Checked only
  against a synthetic log: all five pushes were made in order and taken. In session `agr-2` it
  saw the Divide and made the first push, which the responder did not take in 120 s (the client
  crashed 4 s after entering). **Not yet seen working in the game.**

Server start-up for this schedule: 5 s here with the native codec (`fastServerStart`); upstream
recorded about 16 minutes without it.

## The Tower (upstream: 2 of 5)

| Step | Upstream | Here |
|---|---|---|
| Arrive in the Tower | Running | not tried |
| The story cinematic | Running | The Speaker (167) played and The Awoken (186) ran to its end, each launched by remap from the Director with upstream's step schedules (`docs/ACTIVITY_SURVEY.md`). The reveal (165) not tried. |
| Walk the Tower | In progress | not tried |
| Meet the vendors | Not yet | not tried |
| Reach orbit | Not yet | Orbit and the Director are reached directly with the geared Guardian (`Play Destiny.cmd`), not from the Tower. |

Seen here on 2026-11-29 (owner's session and test sessions `tower-t1`, `tower-t2`):

* **After mission 1 the owner held CONTINUE and arrived in the Tower.** The server log shows the
  Tower served as activity 165 ("world table: activity index 165 -> city_tower_default1") and 36
  squads reported live. The owner's screenshots show the Gunsmith's stall, the Speaker's room and
  the Vanguard hall with **no vendor characters**; the character screen says "You do not yet have
  any ships" although the Arcadia push was taken.
* **From orbit the Tower cannot be picked** with the geared Guardian: its Director slot shows
  "Hangar Stakes - Requirements Not Met".
* **Served in place of a mission launch** (`D1_AH_ACTIVITY_REMAP=166:0`, `world-table-tower.txt`,
  no flags 308/3391) the Tower loads as the social space with its own objective ("Armsday: speak
  to Banshee-44") and a waypoint. Walked to the Gunsmith's stall: **Banshee-44 is not there**, and
  the server logged no live squads on this route.

Vendor characters are therefore missing on both routes here. Upstream's page lists "Meet the
vendors" as not yet done; their notes report vendor prompts and one vendor screen (Executor Hideo)
in the social Tower, with squad counts they call diagnostic.

Tower characters, worked on 2026-11-29 (sessions `tower-t3`, `play-20261129-215814`, `tower-b1`):

* **Why the plaza and hangar are empty.** Every vendor and civilian is a squad the server places.
  Upstream's hand list gives member counts to the 15 squads of Tower North only (group
  `0x8d3f1166`). Upstream's generated table lists the other areas' records: plaza and underwatch
  (`0x8cc31436`, 18 squads: Gunsmith, Cryptarch, Postmaster and others) and hangar
  (`0x19d43443`, 16 squads). `tools/pc-route/New-TowerNpcList.ps1` builds a list with all three
  (147 records and 34 squads added to upstream's 100); the server loaded it (246 records).
* **Not working yet.** Served without the mission sessions' record-authority settings, the Tower
  loads and no squad goes live. Served with them (`Play-Destiny.ps1 -Session tower -TowerNpcs`),
  the game crashed on arrival in two of two runs, with upstream's list as well as the extended one:
  "Unhandled Exception code 0xc0000005 at 0x590d3c0" / "0x567d3c0", right after
  `activity:physics_join`. The low part of the address (`d3c0`) and the lines before it match the
  crash on entering the Divide in mission 1 (`0x57ed3c0`), which is also a moment squads are
  placed. One fault, not yet understood, seems to sit behind both.
* `Destiny.exe` > The Tower starts the stable form (no crash, no characters): at orbit choose
  Set Destination > Earth > Restoration > Launch.

The character screen's Guardian (2026-11-29, `tools/pc-route/Test-CharacterPage.ps1`):

* With the geared Guardian the model never appears on the character screen (a loading spinner
  stays; 90 s waited at orbit) and the three weapon slots show padlocks. In the owner's Tower
  visit after mission 1 (tutorial Guardian, post-game profile pushed) the model did appear, in
  colour, with the first weapon slot open.
* Tried at orbit, one change each, model still absent: the mission session's unlock flags
  (without 308 and 3391); the mission session's roster cards (`roster-def1200-helm-saint14`); a
  full family-3/1 character card built with `d1-oracle character build --inventory
  characters/inventory` and served through `D1_CHARACTER_FILE` (the responder logged it as
  served). A run with the post-game profile gave no picture (the window was not in front).
* Upstream's F47 (open) is the same widget drawn as a black silhouette; their note says it builds
  its model from the family-3/1 card or a family-1/1 view that has never been built.
* `d1-oracle.exe` is now built here (needs `LIBCLANG_PATH` and cmake on the path, both from this
  project's toolchains) and `capture-rig/builds/later-56578/item-content-index.tsv` was generated
  from the owner's packages. It is also what vendor purchases need.

**The character screen's Guardian: found and fixed here (2026-11-29).** Served the mission
route's last profile at orbit, the Guardian appeared (session `charpage-profile2`). Decoded with
`d1-oracle object --tag 0x80801743`, the geared profile and that one differ in completion flags:
the geared one has 65 set, the other the same 65 and 29 more; the Breach rifle pickup sets one of
them (object +0x5627, the only flag byte that differs between `profile-tutorial-t.bin` and
`grants/profile-tutorial-th.bin`). `tools/pc-route/New-GearedProfile.ps1` sets those 29 in the
geared profile and re-encodes it with the client's encoder (round trip identical). With it
(session `charpage-unlocked`): the Guardian is drawn in full and in colour and the primary weapon
slot is open; the special and heavy slots and the ship slot are still padlocked. The Director and
the Earth map open as before (session `profile-default`). `Play-Destiny.ps1` builds and serves
this profile for the orbit and Tower sessions. A rebuilt equipment list (art-arrangement table,
20 slots instead of 14) alone did not help.

## Playing on PC (upstream: 2 of 3 working in the lab)

| Item | Upstream | Here |
|---|---|---|
| 60 fps | Experimental; menus yes, busy gameplay 34-38 fps | Menus 110-120 at a 120 target. Default target 60: in The Speaker cinematic it changed once (to 50); in a mission map the engine ran about 66 updates a second. Busy combat not measured. |
| Mouse | Works in the lab | Menu cursor placed under the pointer (patch 0001), verified at orbit. Mouse look in play: reported working by the player, not measured. |
| Keyboard | Works in the lab; PC key layout "next" | PC layout on by default. Keyboard labels replace the controller icons in prompts for nine buttons (patch 0002), verified on the Director. |

## Beyond the page (upstream's later notes; not on the progress page)

| Item | Upstream | Here |
|---|---|---|
| Restoration (mission 2) | launches; objects do not load (page); first objective and ending with the script bridge (notes) | Black screen: needs the script bridge. |
| The Dark Within (mission 3) | starts (notes) | Map loads and can be walked; no mission logic. |
| Everything else (other missions, strikes, raids, Crucible, patrols, vendors, quests) | not played | not played. Maps are known for 534 of 653 activities; mission logic needs scripts that are not publicly available (`docs/ACTIVITY_SURVEY.md`). |

## The native engine (this project's own track, not on upstream's page)

`Play Native Build.cmd` runs `platinum_banner.exe`, the project's own Win32 + Direct3D 12 engine.
It is not Destiny: its level, weapons, enemies and mission are original placeholder content. Since
2026-11-29 it dresses that level in **real Destiny textures decoded from the user's packages at
start-up** (24 from the Tower's packages in about 2 s), with no emulator involved.

What was verified on the supplied data (`platinum_banner --packages gamedata\packages --oodle DLL
--textures N --out DIR`):

| Fact (lizardpeter/destiny-1 spec, read as documentation) | Checked here |
|---|---|
| Texture2D header is class 32:1, 0x3C bytes, `0xBEEFCAFE` at +0x24 | 726 / 726 headers in the Tower packages |
| The entry record's first word references the pixel data: 1:1 directly, or 65:1 then 5:1 | 30 direct, 696 through 65:1 → 5:1, all resolved |
| GCN format in bits 4..9 of the u16 at +0x06 | BC1 390, BC3 144, BC5 135, BC4 31, RGBA 26 |
| Tiling: 8 × 8 groups of blocks in Morton order, power-of-two padding | Exported images are unscrambled (Iron Banner banners, a Hive sigil, a candle flame, normal maps); data sizes equal the top mip level |

Not yet: meshes (vertex and index buffers), materials, which texture belongs to which surface,
and maps. Those would make it a walkable Destiny content viewer, still without Destiny gameplay.

## Order of work, following upstream's stated "next" items

1. **Play mission 1 through by hand** with the new session and record which of the nine steps
   work here, where it breaks, and the frame rate in combat.
2. **Mission 1 to the Tower in one run**: the post-game pushes (XP, completion, scoreboard),
   CONTINUE, the reveal cinematic (165) and Tower North. Upstream does this with unattended
   tooling; here it needs those pushes made available to a hand-played session.
3. **The Tower**: walk Tower North, vendors (needs `d1-oracle.exe`, not built here).
4. **The Guardian drawn black** (upstream's open rendering fault F47) and the lighting and face
   glitches seen here in cinematics.
5. **Restoration and later missions**: blocked on the mission scripts and the script bridge
   unless access to Blam Network's repository is obtained.

Contributing back: upstream takes issues and pull requests at
https://github.com/p3n1cillin/d1reimagined-source and its emulator fork. The two emulator
patches here (cursor under the pointer; keyboard prompt labels) and the findings on native-codec
start-up time and spaces in paths are candidates. Nothing has been sent; that is the owner's
decision.
