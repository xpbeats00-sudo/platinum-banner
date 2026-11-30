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
| Enter the Wall | Running | **Reached:** the schedule's step 3 moved the Guardian to region 112 (gameplay) 121 s after the join. Not yet played through. |
| Find a weapon | Running | not yet played |
| Grab the rifle | Running | not yet played |
| Fight through the Wall | Running | not yet played |
| Fight through the Fallen | Running | not yet played |
| Find the ship | Running | not yet played |
| Clear out the Fallen | Running | not yet played |
| Mission complete | Running | not yet played. Upstream's post-game screens are pushed by their unattended tooling (`postgame5.sh`), which this launcher does not run. |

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
