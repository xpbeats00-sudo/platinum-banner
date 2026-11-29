# Upstream Audit

Status date: 2026-11-29. Detailed per-repository reports, with component
tables, exact commands and file:line references:

* `research/upstream-comparison/d1reimagined-audit.md`
* `research/upstream-comparison/d1preservation-audit.md`

This page is the summary. "Ran" means executed on this machine (Windows 11,
Rust 1.100 MSVC, Python 3.15); "read" means source/doc inspection only.

## Repositories

| | D1 Reimagined | d1preservation |
|---|---|---|
| URL | github.com/p3n1cillin/d1reimagined-source | gitlab.com/aknumbers/d1preservation |
| Commit | `834bbbb9971ad92231339610986df8a7bfdc58d8` (2026-11-22, 1,059 commits) | `59ffd0797e14a26a6d2e29a45b6761fd4ac29257` (2026-08-11, single squashed commit) |
| Licence | GPL-2.0-or-later for `ps4/`, `tools/`, `lab/`, `tests/`; GPL-2.0-only for headerless PS3 files; `tools/charm_probe` GPL-3.0-or-later | No top-level LICENSE; `d1-server/LICENSE` is GPL-2 and every Cargo manifest says GPL-2.0-or-later. Docs, patches, loadouts and fixtures have no clear grant |
| What it is | Server-side stand-ins + tooling so the **retail PS4 client** runs under a shadPS4 fork | The upstream research snapshot of the same thing, Linux-hosted |

**Neither repository contains a game engine, renderer, or any decoder for
textures, models, animation, audio or shaders.** All combat, AI and scripting
run inside the retail client under emulation. This is the single most
important finding for a native port: upstream gives us container knowledge,
service/protocol knowledge and identifier tables — not engine code.

## Relationship between the two

* 341 common paths under `ps4/`: 264 byte-identical, 77 evolved downstream
  (mostly `d1-oracle`, `d1-activity-host`, `d1-eboot`, `d1-bap`).
* D1 Reimagined added crates `d1-build`, `d1-mp`, `d1-rsat` and credits
  aknumbers and the 2026-08-11 snapshot in `CREDITS.md`.
* Unique to d1preservation: 82 files — fixtures, Ghidra lists/structs, its
  `CLAUDE.md`, `status/cfw-console.md`. **No unique code.**

⇒ D1 Reimagined is the working reference. d1preservation is kept for its
design documents (notably `design/content-and-packages.md`) and provenance.

## Test results (ran)

| Suite | Command scope | Result |
|---|---|---|
| D1R Python | `pytest` in venv `.venvs/d1r` | 860 run, 0 failed, 14 skipped (private inputs / `pwsh` missing) |
| D1R Rust, CI package-tools | as in CI | 7 passed |
| D1R Rust, README whole-workspace build | `cargo build` | **Fails on Windows**: `d1-live`, `d1-replay`, `d1-harness` are Linux-only (ptrace/mmap/mkfifo) |
| D1R Rust, other 16 crates individually | `cargo test -p …` | 1,217 passed, 0 failed, 2 ignored |
| D1R `d1-trace` | `cargo test` | 124 passed |
| D1R Node `tools/script-host` | `npm test` | 20 passed, 3 suites skipped (external script checkout absent) |
| d1p `d1-server` whole workspace | `cargo build --release` | **Fails on Windows** (libclang for unicorn; `d1-live` Linux-only) |
| d1p server crates individually (13 of 17 build) | `cargo test -p …` | 618 passed, 25 failed — 23 need private inputs (01.29 eboot, `runs/`), 2 in `shadnet-server` are CRLF-checkout artefacts |
| d1p `d1-observe` / `d1-trace` | `cargo test` | 11 / 123 passed |
| d1p Python | — | no test suite; 46 scripts parse |

Caveats that matter:

* **Many Rust "passes" are vacuous.** Tests that need the eboot return early
  instead of reporting a skip (72 sites in D1R `d1-activity-host`, 32 in
  `d1-rsat`; 47 of 57 `d1-eboot` tests in d1p). A green count is not evidence
  those code paths work.
* Building needed `protoc`, `libclang` and CMake; the agents supplied them as
  pip wheels inside project venvs. Nothing was installed system-wide.
* No server was started and nothing contacted outside infrastructure. Both
  clones are unmodified (`git status --short` empty).

## Run against the supplied data (ran)

`d1-pkg` from D1 Reimagined, pointed at `gamedata/packages`:

* `verify --blocks` → `packages: 2105 ok, 0 failed`; `blocks: 964151 stored-SHA-1 ok, 0 failed`.
* `stats` → 6,558,338 entries with data; 705,460 / 964,151 blocks (73.2%) compressed.
* `manifest --dry-run` → 1,392 packages, 71,003 bytes, SHA-256 identical to
  upstream's recorded 56578 estate.
* `controls` → fails (goldens pinned to 01.29); expected, ignore.

## Component classification

A = directly reusable · B = reusable with modification · C = research/reference only · D = not suitable for the native port.

| Component | Repository | Status | Reuse | Required work |
|---|---|---|---|---|
| `d1-pkg` container reader / verifier / manifest | D1R (evolved from d1p) | Verified on supplied data | **A** as an external tool | none; used as an independent cross-check of our C++ reader |
| Container format documentation (`design/content-and-packages.md` §2) | d1p | Verified on supplied data (2,105/2,105) | **A** as specification | re-implemented in `src/assets` |
| Tag encoding, generation-chain rules, localisation map | d1p / D1R | Verified | **A** | implemented in `src/assets` |
| Oodle decompression via `d1-oracle` | D1R | Not runnable here (needs 56578 `eboot.elf`); executes game code under Unicorn | **C** | a native runtime needs its own decoder path |
| Investment / vendor / activity table decoders | D1R | Tests pass on fixtures; unverified on supplied data | **B** | port schema knowledge once entries can be decompressed |
| Activity / mission identifier and ordering tables | D1R | Data only | **C** | reference for the future mission framework |
| Protocol codecs (BAP, shadNet, `d1-mp`), account/character/inventory services | D1R | Tests pass | **C** for the native runtime (they answer the *retail client*); **B** as design reference for local persistence | none planned short-term |
| `d1-eboot`, `d1-rsat`, patches, Ghidra scripts, eboot atlas | both | Build-pinned | **C** | only usable with a matching executable |
| `d1-live`, `d1-replay`, `d1-harness`, capture rig, shadPS4 integration | both | Linux-only; do not build on Windows | **D** | — |
| "Mission logic" (opaque sensor-list schedules + Node sidecar running third-party script restorations that are *not* in the repo and are unlicensed) | D1R | Partial / external | **D** as code, **C** as a description of what exists | — |
| `scripts/d1_pkg.py` | D1R | PS3 big-endian only; rejects supplied files | **D** | — |
| Synthetic fixtures | both | Used by passing tests | **C** | ours are generated in-test instead |

## Things upstream gets wrong or leaves stale (observed)

* D1R `builds.json` marks 56578 `addresses_valid: false` while 56578 addresses are used throughout.
* D1R `d1-pkg` prints the format version as "magic" and the platform word as "version".
* d1p `pkg-metadata.py --controls` prints "ALL CONTROLS PASS" with every control skipped.
* d1p's README build command fails on Windows and omits a fourth Rust tree (`d1-scope`).
