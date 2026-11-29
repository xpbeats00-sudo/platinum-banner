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

None of that has been reproduced on this machine.

## What this route needs, and where this machine stands

| Requirement | Source | Status here |
|---|---|---|
| Content packages, build 56578 | your dump | **Have.** 2,105 files, fully verified |
| **Decrypted `eboot.bin`**, CUSA00219 app 01.33 (build 56578, SHA-256 `672f0341…0833`) | dumped from a PS4 you own | **Missing.** Not in the supplied archive |
| `sce_sys` / app metadata for the title | same dump | **Missing** |
| **PS4 system modules** (their check expects 37 decrypted firmware 11.00 modules with a hash receipt) | dumped from your console | **Missing** |
| shadPS4 fork `p3n1cillin/d1reimagined-shadps4` branch `d1` | public, GPL-2.0-or-later | **Cloned** as submodule at `73ef311` (45 nested submodules not yet fetched); **not built** |
| clang-cl (their script pins official LLVM 23.1.3) to build the fork | llvm.org release, or the Visual Studio "C++ Clang Compiler for Windows" component | **Missing** |
| CMake, Ninja, MSVC, Windows SDK | — | Have (project-local CMake/Ninja; VS 2022 17.14) |
| Rust services (`ps4/d1-server`) | D1 Reimagined | Buildable per crate on Windows; their launcher runs them **inside WSL** |
| **WSL** (their Windows launcher starts the servers with `wsl.exe`) | Windows feature | **Broken here**: `wsl --status` returns `REGDB_E_CLASSNOTREG` |
| PowerShell 7 (`pwsh`) for their scripts | Microsoft | **Missing** (only Windows PowerShell 5.1) |
| ~50 loopback host redirects in the Windows `hosts` file | their `d1-hosts.txt` | Not applied (needs admin) |
| Firewall rule blocking the emulator's outbound traffic | their readiness check | Not applied (needs admin) |
| Vulkan-capable GPU | — | Have (RTX 5060 Laptop, 32 GB RAM, i7-14650HX) |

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

## What I can do next without anything from you

* Fetch the fork's nested submodules and build `shadPS4.exe` — once a clang-cl
  toolchain is available (a download I'd want your OK for; see below).
* Build the Windows-buildable service crates and run their offline tests
  (already done once in the audit: 1,217 passed across 16 crates).
* Prepare a `paths.json` layout mapping their expected folders onto this
  project's `gamedata/` and `third_party/` without copying 50 GB.

## What needs your decision or action

* **Supply** the decrypted 01.33 `eboot.bin`, `sce_sys`, and firmware modules
  from your own console (placed under `gamedata/`, which is git-ignored).
* **Approve or perform** the system-level changes: repair/enable WSL, install
  PowerShell 7, hosts-file redirects, the outbound firewall rule.
* **Approve a toolchain download:** LLVM 23.1.3 for Windows from the official
  LLVM GitHub releases (hundreds of MB, extracted project-locally), or add the
  Clang component through the Visual Studio Installer yourself.
* **Decide** on point 2 above.

## Relation to `platinum_banner.exe`

The native runtime and package reader in `src/` remain useful as an
independent inspection and verification tool for your data. They do not run
the game and are not a substitute for this route.
