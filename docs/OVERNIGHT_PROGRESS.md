# Overnight Progress Log

Sprint started at `08ea748` (2026-11-29). Each milestone was compiled and
tested before it was committed. Resume point: `b2b4506`, branch
`dev/native-port`, working tree clean.

## Milestone log

| # | Task | Commit | Tests at commit | Result |
|---|---|---|---|---|
| 0 | Audit; baseline and parity docs | (in `d11f031`) | 6/6 ctest | `OVERNIGHT_BASELINE.md`, `NATIVE_ROADMAP_PARITY.md` |
| 1 | Asset pipeline: decompressor interface, decoded-size rule, optional runtime loader, RIFF/WAVE parser, catalog and audio reports | `d11f031` | 6/6 ctest, 36 unit | 166,669/166,669 audio stream entries readable and valid WAVE |
| 2 | Engine systems (config, bindings, fullscreen, textures); gameplay framework; saves | `784c96a` | 6/6 ctest, 64 unit | scripted headless mission playthrough passes |
| 3 | Navigation grid, autopilot driver, cumulative kill objectives | `b550ec7` | 66 unit | autopilot clears the bundled arena headless |
| 4 | Native play mode in the executable | `fb216d6` | 7/7 ctest (RelWithDebInfo and Debug) | real executable completes the mission under autoplay |
| 5 | XAudio2 audio with procedural effects; render interpolation | `b2b4506` | 8/8 ctest, 67 unit | audio output path verified on device |
| 6 | Enemies follow the navigation grid (A*, ledge jumps, stuck replanning); enemies and third-person body interpolated | (this commit) | 8/8 ctest (RelWithDebInfo and Debug), 68 unit | enemy reaches a target behind a wall and on a raised platform; autoplay mission 16.0 s, 5 kills, 0 deaths |

## Bugs found and fixed during the sprint

| Bug | Found by | Fix |
|---|---|---|
| Save checksum never matched (trim kept the trailing newline) | `save_round_trip_and_tamper_detection` | trim `\n` too |
| Test indexed an empty weapon list after a failed load (crash) | same test | guard; plus unbuffered test output so crashes keep their log |
| Sprint test ran into the crouch test's ceiling block | `character_sprint_crouch_and_headroom` | separate open world for the sprint part |
| Kills made before a "defeat" objective became current were lost, so missions could become unfinishable | autopilot test | per-tag kill tallies from mission start; objectives settle immediately |
| Arena steps rose 1.0 m but the jump reaches ~0.98 m | review of level vs controller | steps lowered to 0.8 m |
| Autopilot oscillated behind a tall block | autopilot test | grid navigation with A* |
| Navigation never connected ledges (clearance check blocked cells beside steps) | navgrid test | ignore geometry below jump height in the clearance check |
| Viewmodel oversized | captured frame review | smaller, further out |

## User-supplied files (2026-11-29, after the sprint)

The user supplied a local folder (git-ignored, never committed) with:

| File | Check | Result |
|---|---|---|
| `eboot.bin` | `tools/validate_executable.py` | **MATCH** — SHA-256 `ebee5df2…7a2a02`, the pinned 01.33 launch image `56578.17.04.12.1251.evil`; PS4 SELF container (not an analysis-ready ELF) |
| `sce_sys/param.sfo` | parsed | `TITLE_ID=CUSA00219`, `VERSION=01.33`, `CONTENT_ID=UP0002-CUSA00219_00-DESTINYTHEGAME01` |
| 37 system modules (firmware 11.00) | SHA-256 vs the folder's manifest | 37/37 match; all plain ELF |
| `oo2core_3_win64.dll` (Oodle 3, two builds) and `oo2core_9_win64.dll` | PE x64, exports `OodleLZ_Decompress` | Oodle 3 tested below |

`pb_tests --gamedata gamedata\packages <oo2core_3 DLL>`: 132 sampled
packages, 386,264 entries read (13.9 GiB), **340,861 of them through
compressed blocks, 0 decompression failures**; 2,105/2,105 tables verified.
The Oodle blocker is lifted for the user's machine. The DLL is never bundled.

## Current blockers (unchanged by the sprint)

* ~~Game executable, `param.sfo`, console system modules~~ — supplied and
  verified (above).
* ~~Oodle decoder~~ — supplied; decodes real blocks (above).
* Emulator route still needs the user's approval for the machine changes
  (PowerShell 7, lab address 10.77.0.2, firewall rule) and a decision on
  upstream's client patch that turns off a signature check.

## Next task

See `SEVEN_HOUR_ENGINEERING_REPORT.md` section J.
