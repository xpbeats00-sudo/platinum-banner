# Executable Validation

Status date: 2026-11-29. How to check a file you have lawfully obtained. The
tooling here only reads bytes that are already readable. It does not decrypt,
unwrap, patch or convert anything, and it never writes to its input.

No executable has been validated yet. This document describes the procedure;
it records no result.

## Three kinds of file that get confused

| Kind | What it is | First bytes | Usable for analysis? |
|---|---|---|---|
| **Tiger content package** (`ps4_*.pkg` in the supplied archive) | the game's data container; not encrypted at container level, mostly Oodle-compressed inside | `18 00 07 00` | Not an executable. Inspect with `platinum_banner --package-info` |
| **PS4 install package** (Sony `.pkg` from disc or store) | the installer format; contents encrypted for consoles | `7f 43 4e 54` | No. Not opened by this project |
| **PS4 SELF** (`eboot.bin` as stored on a console) | a signed container around the program | `4f 15 3d 1d` | No. Analysis tools need the plain ELF |
| **Plain ELF** (`eboot.elf`) | the program image itself | `7f 45 4c 46` | Yes, if it is the expected build |

Both the content packages and the installer use the extension `.pkg`; they are
unrelated formats.

## Step 1 — place the files

Under `gamedata\` (git-ignored; never commit these):

```
gamedata\CUSA00219\eboot.bin
gamedata\CUSA00219\sce_sys\param.sfo
gamedata\eboot.elf
```

Work on copies; keep your originals elsewhere, unmodified.

## Step 2 — identify, hash and compare

```powershell
python -I tools\validate_executable.py gamedata\eboot.elf gamedata\CUSA00219\eboot.bin gamedata\CUSA00219\sce_sys\param.sfo --json research\findings\executable-validation.json
```

For each file the tool prints:

* size and SHA-256;
* kind (one of the four above, `param-sfo`, or `unknown`);
* for an ELF: class, byte order, machine, type, entry point, and each loadable
  segment with a check that it lies inside the file;
* for `param.sfo`: `TITLE_ID`, `CONTENT_ID`, `APP_VER`, `VERSION`, `CATEGORY`;
* any Destiny build label readable in the file (form `NNNNN.YY.MM.DD.HHMM.evil`);
* comparison with the images pinned in
  `third_party\d1reimagined-source\ps4\capture-rig\builds.json`;
* a verdict, and whether the file is analysis-ready.

Exit code 0 means every file given matched a pinned image; 2 means at least
one did not (a `param.sfo` never "matches" — read its fields instead).

## Step 3 — read the result

| You see | Meaning |
|---|---|
| `MATCH: later-56578 analysis image (ELF)` and `analysis-ready: True` | the expected 01.33 program image |
| `MATCH: later-56578 launch image (eboot.bin)` | the expected launch file; whether it is analysis-ready depends on its kind |
| `MATCH: 01.29 ...` | the older reference build, not the target for this data set |
| kind `elf`, `NOT A MATCH` | a readable program image of a different build or region, or an altered file. Check the build label line and `param.sfo` |
| kind `ps4-self` or `ps4-install-pkg` | a console-format container; not usable as it stands. This project will not convert it |
| size equal but hash different | not the same file; do not use build-specific addresses with it |

Expected values for the target build:

| | |
|---|---|
| `TITLE_ID` | `CUSA00219` |
| `VERSION` | `01.33` (upstream reports its copy's `APP_VER` as `01.00`, from a repack) |
| Build label | `56578.17.04.12.1251.evil` |
| ELF | 29,249,016 bytes, SHA-256 `672f03411c0503dfbcda804cbb9fb27cdd9a8d73a8bcb71bf0c4f688073b0833` |
| `eboot.bin` | 29,276,248 bytes, SHA-256 `ebee5df27aca00057f223b96edab461917e1a7e837b4017b7d6d84b0ae7a2a02` |

A match is the only basis on which build-specific upstream material
(addresses, patches, lab scripts) may be used. Record the JSON report with
the date; never record a file as verified without it.

## Step 4 — full readiness check

```powershell
powershell -ExecutionPolicy Bypass -File tools\pc-route\Test-PcRouteReadiness.ps1
```

This repeats the hash checks and adds the emulator, services, content
packages, system modules and machine settings.

## Step 5 — Ghidra import (only for a matching, analysis-ready ELF)

Upstream's procedure is `third_party\d1reimagined-source\ps4\design\ghidra-bringup.md`
with the scripts in `ps4\ghidra\`. Summary of the configuration it uses:

| Setting | Value |
|---|---|
| Ghidra | 12.1.2, with JDK 21 |
| Loader | ELF |
| Language | x86, 64-bit, little-endian (`x86:LE:64:default`) |
| Compiler spec | gcc (System V AMD64 calling convention; the program is a clang build) |
| Image base | as given by the ELF's program headers; do not rebase |
| Memory | about 48 GB heap for headless analysis; about 2 GB project on disk |
| Auto-analysis | upstream turns discovery analyzers off and seeds functions from its own atlas first |
| Verification | upstream's `D1Verify` byte controls must pass before anything is cited |

Caveats:

* The shipped seed lists and struct table (`d1preservation\ghidra\lists`,
  `structs`) are for the **01.29** executable. Using them on 01.33 would label
  the wrong addresses. For 01.33 the atlas has to be regenerated from your own
  file with upstream's generators.
* The Ghidra project and any decompiled output are derived from the game's
  code. Keep them outside the repository, as upstream does.
* Ghidra output is a hypothesis about the program, not ground truth.

## Tests

`tests\tools\test_validate_executable.py` (9 cases, synthetic files only):
format identification, ELF parsing, registry matching, altered-file
detection, truncated and foreign-architecture ELFs, container handling,
`param.sfo` parsing, exit codes, and a check that the input file is left
untouched. It runs as the `validate_executable_tool` ctest.
