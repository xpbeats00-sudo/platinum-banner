# Activity survey

Status date: 2026-11-29. Build 56578 (package 01.33), emulated client with D1 Reimagined's
stand-in services at `834bbbb`. Regenerate the tables with
`python -I tools\pc-route\survey_activities.py --csv gamedata\activity-survey.csv`.

## Stage 1 — what the services have to work with (data, not gameplay)

The game lists 653 activities. For each one the stand-in services need a **world** (which map
and where the player starts) and, for anything with enemies or objectives, the **mission
script** that Bungie's servers used to run. This table counts what D1 Reimagined's generated
tables hold. **It is not an in-game result**: it says what could be attempted.

| Family | Activities | World: checked against live capture | World: generated only | World: missing | Restored script | Stub only | Served by today's session | Seen running |
|---|---|---|---|---|---|---|---|---|
| Story / quest | 196 | 45 | 146 | 5 | 108 | 83 | 2 | 3 |
| Cinematic | 12 | 5 | 4 | 3 | 6 | 3 | 0 | 3 |
| Strike | 248 | 14 | 225 | 9 | 104 | 135 | 0 | 0 |
| Raid | 17 | 1 | 16 | 0 | 5 | 12 | 0 | 0 |
| Arena | 19 | 0 | 16 | 3 | 0 | 16 | 0 | 0 |
| Patrol | 10 | 4 | 5 | 1 | 0 | 0 | 0 | 0 |
| Social space | 20 | 2 | 15 | 3 | 0 | 0 | 0 | 1 |
| Crucible | 122 | 0 | 35 | 87 | 0 | 0 | 2 | 1 |
| Other | 9 | 1 | 0 | 8 | 1 | 0 | 0 | 0 |
| **All** | **653** | 72 | 462 | 119 | 224 | 249 | 4 | 8 |

Reading it:

* **World known for 534 of 653**, but only 72 were checked against a recording of the live
  game; 462 are generated from the client's data and, in upstream's words, "none of the
  generated rows has been served in the lab".
* **A restored script exists for 224** (story missions such as A Guardian Rises, Restoration,
  The Dark Within, The Warmind, The Last Array, The Dark Beyond, The World's Grave, The Sword of
  Crota, … The Black Garden, and later expansions). The scripts themselves are a separate
  community restoration ("Fukugen Daihon", run through Blam Network's script host) that is
  **not in the repository and not on this machine**. Without them an activity can at most load
  its map: no enemies, objectives or completion.
* **Today's session serves 4 activities**: 410 and 416 (the Moon Crucible map used as the boot
  world), 164 (A Guardian Rises) and 168 (The Dark Within), from upstream's hand-made table.
  Everything else launched from the Director has nothing behind it.
* **Seen running: 8.** Seven are upstream's own reports (below); one is this machine's boot world.

| # | Activity | Seen by | What was seen |
|---|---|---|---|
| 0 | Tower | upstream | Tower North loads populated; vendors open |
| 164 | A Guardian Rises | upstream | each half plays with the restored scripts; no single start-to-finish run |
| 165 | the reveal cinematic | upstream | plays and ends, then Tower North |
| 166 | Restoration | upstream | first objective and ending work; middle not played through |
| 167 | The Speaker | upstream | played start to finish from a step schedule (lab remap) |
| 168 | The Dark Within | upstream | starts; first encounter does not trigger |
| 186 | The Awoken | upstream | both cinematics played (lab remap) |
| 410 | Moon Crucible map | here | boot world; orbit reached |

Strikes and raids additionally need other players: the client matchmakes ("Searching for
Guardians 1 / 3") and the stand-in answers with an empty result, so a strike launched from the
Director searches forever (seen here on The Summoning Pits). Upstream has not launched one.

## Stage 2 — in game (started: 3 activities)

`tools\pc-route\Invoke-ActivitySurvey.ps1 -Activities "164,168"` runs one full session per
activity: it boots the game, clicks Set Destination > Earth > the Restoration node > LAUNCH
(`Drive-D1.ps1`), has the stand-in serve the activity under test in Restoration's place
(`D1_AH_ACTIVITY_REMAP`), then records the game's own state log, its messages and frames for
150 s. Output: `gamedata\survey\<index>\` and `gamedata\survey\results.csv`. About six minutes
per activity; it uses the mouse and keyboard throughout.

Results on this machine (build 56578, fork `73ef311` + patches 0001-0002, 1920 × 1080):

| # | Activity | Server settings | Result | Detail |
|---|---|---|---|---|
| 164 | A Guardian Rises | hand-made world table | **entered world** (`activity:in_world`) | The map loads and the Guardian can move and shoot. No enemies, objectives or progression: there is no mission script running. |
| 168 | The Dark Within | hand-made world table | **entered world** (`activity:in_world`) | Same: map only. A player's frame shows first person, HUD and weapon at 60 fps. |
| 166 | Restoration | generated world only | black screen, stuck in `activity:initial_slice_set_loading` | The client logs "Region 'PUB56.56' is PUBLIC but not yet connected": the mission starts in a public area and nothing hosts one. |
| 166 | Restoration | generated world + public host + matchmaking stand-ins | black screen, same state | The public session now connects (the client joins it and is sent the area's list), but the host logs "serving no region records and no mission steps" and "bundles not started: no mission-script bridge yet". It needs the script bridge. |
| 167 | The Speaker (cinematic) | generated world + `D1_AH_MISSION_STEPS` (`cine-speaker-steps.txt`) | **cinematic played** | Frames show the Speaker, his orb and the Guardian; the client reported the cinematic start (incident 2681). The session was stopped before its end, so the ending and return to orbit were not seen in this run. |
| 186 | The Awoken (cinematic) | generated world + `D1_AH_MISSION_STEPS` (`cine-awoken-steps.txt`) | **entered world, then returned to orbit by itself** | States: `activity:in_world` > `cleanup` > `setup:orbit_loading`. Frames were not kept (another window was in front of the game). |
| — | The Summoning Pits (strike, launched by hand) | today's session | "Searching for Guardians 1 / 3" forever | Matchmaking has nobody to return. |

What this establishes:

* **A map can load and be walked without its mission** when the activity starts in a private
  area and the stand-in has its world (two of two tried).
* **An activity that starts in a public area does not load** with worlds alone, nor with the
  public host added; upstream reached Restoration's spawn only with the script bridge running.
* **No mission logic runs here at all.** That needs the restored scripts ("Fukugen Daihon"),
  Blam Network's script host, Node, upstream's content bundle export and `d1-oracle`, none of
  which are set up on this machine.
* In the world the engine ran about 66 updates a second here, so the frame-rate governor
  settled at 60 (menus: 110-120).

Reported by the player during the cinematics, not yet investigated: some lighting glitches,
glitches on characters' faces, freezes and stutter, and long loading before a cinematic.
Measured alongside: the frame-rate governor fell to 40 during The Speaker ("70 ran at 45
ticks/s"), and the activity host took 2.5 minutes to prepare a cinematic's lists before it would
accept the launch (launching earlier gives "error connecting to bap" / "currant"; the survey
runner now waits for the host). The fork's `D1_OCCLUSION` and `D1_STENCIL_CLEAR_MASK` fixes were
off in these runs; the launcher now turns them on (`renderFixes`).

An error seen during this work and its cause: "Could not connect to the Destiny servers …
currant" appeared when the activity server had exited (a bad activity number passed by the
survey script, since fixed). It means the client lost its activity host.

## Mission logic: what the script bridge needs, and why it is blocked here

Investigated 2026-11-29 from the pinned checkout (nothing downloaded, nothing run).

| Piece | Where it comes from | State here |
|---|---|---|
| Sidecar (`tools/script-host/src/sidecar.mjs`), no npm dependencies | D1 Reimagined repository | present |
| Node 22 or newer | installed program | present |
| Committed tables (activities, slice states, incidents, worlds) | D1 Reimagined repository | present |
| `d1-oracle.exe` | — | not needed by the bridge (only by vendor and loadout replies) |
| BullShcript (script compiler and runtime, MIT) | Blam Network's `tiger` repository, pinned commit `82c57cb4` | **unavailable** |
| gibbon (package reader the bundle exporter uses, MIT) | same repository | **unavailable** |
| Content bundle export (`tools/script-host/tools/export-bundles.mjs <packages> <out>`; about 90 s, 44 MB, from the user's own packages) | generated locally, but needs gibbon | **blocked by the line above** |
| Fukugen Daihon 56578 mission scripts (380 files) | same repository, `packages/fukugen-daihon/destiny1/v56578_17_04_12_1251_evil` | **unavailable** |

* **`github.com/Blam-Network/tiger` is not publicly reachable**: the page and GitHub's public
  API both return 404 (checked 2026-11-29), and the organisation's nine public repositories do
  not include it. D1 Reimagined's contributors work from private local checkouts.
* Upstream's own licensing notes (`ps4/design/licensing.md`, `notes/related-projects.md`): the
  scripts carry **no licence**; a licence from Blam Network "is still being sought"; the
  repository also holds scripts decompiled from a leaked pre-release build, which upstream calls
  "Bungie's own code" and does not quote; the 56578 set is described as one contributor's
  reconstruction. Upstream allows itself to read and run them from a local checkout only.
* If a checkout were available, the bridge can be added to this project's launcher through
  extra server settings alone (no `d1-full-game.ps1`). Two known traps: the sidecar command is
  split on spaces (both Node's and this repository's paths contain one), and several table
  paths default to being relative to the working directory.
* Even with everything in place, upstream has seen in game only A Guardian Rises (in two
  halves), the reveal cinematic, Restoration's first objective and ending, and the start of The
  Dark Within. Every other mission's script has only been run offline.

Not blocked: The Speaker (167) and The Awoken (186) cinematics were played upstream from
hand-made step schedules that are in the repository, without the scripts.

To continue the survey:

1. Serve the generated worlds (`D1_AH_WORLDS`, `D1_AH_WORLDS_ACTIVITIES=all`, with the public-host
   settings upstream's `full-game.env` pairs with them), without the script bridge.
2. Launch activities, either by hand from the Director or by `D1_AH_ACTIVITY_REMAP=A:B` (the
   stand-in serves activity B when the client launches A) with one fixed menu path.
3. Record per activity from the logs: the world served, whether the client reached `in_world`,
   errors, and a captured frame.

Each launch is minutes of loading, so all 653 is tens of hours; the 196 story and quest
missions, or one of each distinct world (about 225), are the sensible first sets. What this can
establish is "loads and can be walked around". Whether a mission plays as it did in 2014-2017
needs the restored scripts and a reference to compare with, which is upstream's ongoing work.
