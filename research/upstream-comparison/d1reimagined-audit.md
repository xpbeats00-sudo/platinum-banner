# Audit: p3n1cillin/d1reimagined-source @ 834bbbb

Audited 2026-11-29 on Windows 11, Rust stable-msvc, Python 3.15.2, clone at
`C:\Platinum Banner\third_party\d1reimagined-source` (main, `834bbbb9971ad92231339610986df8a7bfdc58d8`,
commit dated 2026-11-22). Paths below are relative to that clone unless absolute.

Every statement is marked **[RAN]** (I executed it here) or **[READ]** (source or docs only, not executed).

---

## 1. Verdict

- The repo is **not an engine and not an asset pipeline**. It is a server-emulation and
  reverse-engineering lab: the retail PS4 executable runs unmodified-ish in a shadPS4 fork, and Rust
  services impersonate PSN, Bungie sign-on/BAP and the activity host. [READ] `README.md:3`, `docs/ARCHITECTURE.md`
- The one directly useful piece for a native runtime is the **Tiger `.pkg` container reader `d1-pkg`**
  (Rust, no proprietary dependency). It read and fully verified the local estate. [RAN]
- **Nothing in the repo decodes textures, models, audio, strings-as-assets, shaders or maps.** [READ, grep]
  Content work is limited to investment/vendor/activity tables.
- **Decompression is the blocker.** 73.2% of local blocks are Oodle-compressed [RAN]. The repo has no
  Oodle implementation; it executes the game's own decoder out of a decrypted `eboot.elf` under Unicorn,
  keyed to two exact eboot SHA-256s. No eboot is present under `C:\Platinum Banner\gamedata`, so no
  block was decompressed in this audit.
- Licence is GPL (2.0-or-later for the PS4 tree). Linking any of it into the C++ runtime makes the
  runtime GPL. Running it as a separate tool does not.

---

## 2. What was run, and results

### 2.1 Environment additions (all inside the venv, nothing system-wide)

```
python -m venv "C:\Platinum Banner\.venvs\d1r"
pip install --only-binary=:all: -r requirements.txt        # cryptography numpy pillow capstone
pip install --only-binary=:all: protobuf-protoc-bin libclang cmake ninja
```

The second line was needed because the Rust workspace needs `protoc` (shadnet-proto), `libclang`
(bindgen for unicorn-engine-sys) and CMake (unicorn). Env used for cargo:
`PATH=<venv>\Scripts;...`, `PROTOC=<venv>\Scripts\protoc.exe`,
`LIBCLANG_PATH=<venv>\Lib\site-packages\clang\native`.

### 2.2 Python (CI command, `README.md:83`) [RAN]

`python -m unittest discover -s <dir> -p 'test_*.py'` with `PYTHONDONTWRITEBYTECODE=1`:

| Suite | Ran | Result | Skipped |
|---|---|---|---|
| `server` | 225 | OK | 1 (private PS3 schema absent) |
| `scripts` | 249 | OK | 0 |
| `tests` | 304 | OK | 13 |
| `tools/content_capture` | 82 | OK | 0 |
| **Total** | **860** | **0 failures** | **14** |

Skip conditions in `tests/` [READ]: `D1_EBOOT`/`D1_REPO` unset (`test_crucible_limits.py:75`,
`test_dismantle_evidence.py:106`, `test_new_guardian_defaults.py:106`, `test_rtti_catalog.py:63`,
`test_incidents_56578.py:103`), private manifest/worlds inputs (`test_world_table.py:272,291`,
`test_scripts_table.py:132`), and `pwsh` not installed (`test_contained_boot_taps.py:30`,
`test_full_game_profile.py:157`).

### 2.3 Rust

**CI package-tools job (`ps4/README.md:60`)** [RAN], no extra tooling needed:

```
cd ps4/d1-server
cargo test --locked -p d1-pkg --bin d1-byte-scan --bin d1-platform --bin d1-pkg-header-audit
```
3 + 2 + 2 = **7 passed, 0 failed**. `d1-byte-scan controls` and `d1-platform controls` both report `"passed": true` [RAN].

**README workspace command fails on Windows** [RAN]:

```
cargo test --workspace --exclude d1-oracle --exclude d1-activity-host
```
- First attempt (no protoc/libclang): `shadnet-proto` build script panics, `Could not find protoc`;
  bindgen: `Unable to find libclang`.
- With the venv toolchain: `error: could not compile d1-live (lib) due to 66 previous errors`
  (`std::os::unix`, `libc::ptrace`, `mmap`, `waitpid`; `crates/d1-live/src/proc.rs:27`).
- Excluding `d1-live` and its dependent `d1-replay`: `could not compile d1-harness (lib) due to 21
  previous errors` (`crates/d1-harness/src/pad.rs:63`, `mkfifo`, `ioctl`).

`d1-live`, `d1-replay`, `d1-harness` (and standalone `d1-scope`) are **Linux-only**. CI's
`rust-workspace` job is `ubuntu-latest` only (`.github/workflows/ci.yml:79-104`); only the package tools
are tested on Windows upstream.

**Per-crate run, `cargo test --locked --no-fail-fast -p <crate>`** [RAN], all exit 0:

| Crate | Passed | Failed | Ignored |
|---|---|---|---|
| d1-pkg | 26 | 0 | 0 |
| d1-build | 3 | 0 | 0 |
| d1-bap | 206 | 0 | 0 |
| d1-eboot | 41 | 0 | 0 |
| d1-mp | 39 | 0 | 0 |
| shadnet-wire | 5 | 0 | 0 |
| shadnet-proto | 0 | 0 | 0 |
| shadnet-server | 72 | 0 | 0 |
| d1-loadout | 25 | 0 | 0 |
| d1-forge | 9 | 0 | 0 |
| d1 | 10 | 0 | 0 |
| d1-run | 18 | 0 | 0 |
| d1-oracle | 106 | 0 | 0 |
| d1-rsat | 40 | 0 | 1 |
| d1-responder | 225 | 0 | 1 |
| d1-activity-host | 392 | 0 | 0 |
| **Total** | **1,217** | **0** | **2** |

Not built/tested: `d1-live`, `d1-replay`, `d1-harness` (compile errors above), `d1-scope`, `d1-observe` (not attempted).

`cargo test --locked --manifest-path ps4/d1-trace/Cargo.toml --no-default-features`: **124 passed, 0 failed** [RAN].

**Caveat on those pass counts.** Tests needing the eboot or the 01.29 dump do not report as skipped;
they `return` early and count as passed. Occurrences of `else { return }` per crate [RAN grep]:
d1-activity-host 72, d1-rsat 32, d1-responder 15, d1-oracle 9, d1-pkg 8, d1-eboot 3. Example:
`crates/d1-pkg/src/lib.rs:775-784`. So a large share of the d1-oracle, d1-rsat and d1-activity-host
passes are vacuous here. `d1-eboot`'s two golden suites need the opt-in `private-fixtures` feature
(`crates/d1-eboot/Cargo.toml:34`) and were not run.

### 2.4 Node (`tools/script-host`) [RAN]

`node --test`: 20 passed, 0 failed; three suites skipped with `no built BullShcript checkout (set
D1_BULLSHCRIPT_DIR)`. I did not clone Blam-Network/tiger.

### 2.5 Repository state after the audit [RAN]

`git status --short` prints nothing. `git status --short --ignored` shows only
`ps4/d1-server/target/` and `ps4/d1-trace/target/`. No server was started; no network use beyond
crates.io and PyPI.

---

## 3. Package tooling (task 3a)

### 3.1 `d1-pkg` — the PS4 container reader

- Path: `ps4/d1-server/crates/d1-pkg/` (`src/lib.rs` 834 lines, `src/manifest.rs` 935,
  `src/bin/d1-pkg.rs` 449). Rust, GPL-2.0-or-later. Dependencies: `d1-build`, anyhow, clap, serde,
  sha1, sha2 only (`Cargo.toml`). No Oodle, no DLL.
- Format handled: Tiger package, little-endian, header word0 = 24, word1 = 7 (the tool prints these as
  "magic 0x0018 version 7"; `scripts/d1_pkg.py:52` names platform 7 `ps4` and word0 the format version).
  Layout documented at `lib.rs:9-44`: 0x140-byte header, entry table (0x10 records), block table (0x20),
  named-tag table (0x44), each with a SHA-1 in the header; block records carry SHA-1 of **stored** bytes.
- Generation chain: a block record names the patch generation whose *file* holds the bytes;
  `Estate` resolves across `_0.._N` files (`lib.rs:445-517`).
- Tag hash: `0x80000000 | (pkg_id + 0x400) << 13 | index` (`lib.rs:71-87`).
- **No decryption is involved.** No AES/nonce handling exists in the crate, and stored-block SHA-1s
  verify directly on the local files. (The header RSA signature is described at `lib.rs:12-13` but not checked.)
- **No decompression.** `extract-block` writes stored (still compressed) bytes (`d1-pkg.rs:50-58`).
- **No resource typing.** The entry `u04` type/subtype word is carried opaque (`lib.rs:96-98`).
  Classification is limited to raw-blob / self-classed / headered, used to validate a decompressor
  (`lib.rs:603-712`).
- Tests: 26 pass; the 3 that read real data target an absent 01.29 dump and return early.

Subcommands (`d1-pkg.rs:30-133`): `info`, `blocks [--compressed-only] [--json]`,
`entries [--block N] [--json]`, `extract-block <pkg> <index> -o <file>`,
`verify-plain <pkg> <index> --plain <file>`, `verify [--blocks]`, `stats`, `manifest`, `controls`.
Global `--dir <packages dir>`; without it the path comes from `ps4/capture-rig/builds.json`.

**Invocation used** [RAN] (binary built with `cargo build --locked --release -p d1-pkg --bins` into a scratch target dir):

```
d1-pkg.exe --dir "C:/Platinum Banner/gamedata/packages" info ps4_arch_fotc_006d_0
d1-pkg.exe --dir "C:/Platinum Banner/gamedata/packages" verify --blocks
```

**Real output on the local estate** [RAN]:

```
ps4_arch_fotc_006d_0.pkg
  magic 0x0018  version 7  id 109  gen 0  locale 0
  guid 0xdc5e61067b399a7f  timestamp 1404195462  build 41345  rev 3
  build string: live tool_lib test pc_x64 41345.14.06.30.2046.live 14.06.30 2046
  entries 161    @ 4096        blocks 5      @ 8192        symbols 0      @ 4096
  declared size 514048 / actual 514048
  tables: entry=Some(true) block=Some(true) symbol=None size=true  layout_ok=true
  blocks compressed: 5/5

ps4_arch_cabal_005b_4.pkg  ... entries 664, blocks 680, compressed 680/680
  blk 679 off 38912 stored 10038 gen 4 ... OK      (blocks 0-678 resolve to gen 2's file)
  680 blocks, 0 stored-SHA-1 mismatches

stats:   packages 2105  blocks 964151  entries-with-data 6558338  symbols 4878
         compressed blocks 705460/964151 (73.2%)
verify:  packages: 2105 ok, 0 failed
verify --blocks:  blocks: 964151 stored-SHA-1 ok, 0 failed
```

So the extraction at `C:\Platinum Banner\gamedata\packages` is complete and intact by the container's
own hashes: 2,105 files, 52,700,203,008 bytes. `Estate::load` of all 2,105 tables takes about 0.25 s
warm; `verify --blocks` (reads everything) finished in under 10 minutes.

Build strings present in the local headers [RAN, own read-only script]: 41345 (250 files), 46419 (477),
51854 (685), 52553 (235), 53559 (213), 55707 (216), 56578 (29). All word0 = 24, word1 = 7.

`manifest --dry-run` on the local estate [RAN]: `1392 packages, 71003 bytes, policy=all-generations,
lang=en`. Those are the exact count and size recorded for upstream's 56578 estate
(`ps4/capture-rig/builds.json`, `manifest_bytes: 71003`, 1,392 packages), and the `controls` row for
that policy printed sha256 `50f2b138...15bb0`, equal to `manifest_sha256` there. The local package
set therefore has the same ids and GUIDs as upstream's 56578 estate.

`d1-pkg controls` on the local estate reports **CONTROL FAILURE** [RAN]: its goldens are pinned to
the 01.29 estate (1,644 packages expected, 2,102 found). Expected for this estate, not a defect in the data.

### 3.2 Decompression: `d1-oracle oodle` [READ; refusal RAN]

- Path: `ps4/d1-server/crates/d1-oracle/src/oodle.rs`, `harness.rs`. Depends on `unicorn-engine`
  2.1.5 (GPL-2.0, bundles QEMU), built with CMake + bindgen. It built here on MSVC with the pip wheels [RAN].
- It maps the decrypted eboot and calls three functions by address (scratch-size query, create,
  `OodleLZDecoder_DecodeSome`). Addresses exist for exactly two images, selected by SHA-256
  (`oodle.rs:59-104`): 01.29 (`7271fcb9...7954`) and 56578 (`672f0341...0833`,
  entry `0x126CA00`). Any other image: "no Oodle entry points measured" and it refuses.
- Blocks decode to at most 0x40000 bytes; termination must be on input exhaustion; entries can span
  blocks (`oodle.rs:22-33`).
- Invocation: `D1_EBOOT=<eboot.elf> D1_PKGDIR=<packages> d1-oracle oodle block --pkg <name> --block <n> -o out.bin`,
  `d1-oracle oodle entry --tag 0x... | --pkg <name> --index <n> -o out.bin`, `d1-oracle oodle controls`.
- Here: `d1-oracle oodle block ...` → `error: eboot: The system cannot find the path specified`;
  `oodle controls` → FAIL, 01.29 dump absent. **No decompressed byte was produced in this audit.**
- Upstream reports about 0.83 s per block in the Python harness and "faster" in Rust
  (`ps4/capture-rig/oodle/README.md`). At 705,460 compressed blocks that is far too slow for runtime
  loading or a full-estate bake without parallelism; it is a correctness oracle.

Other Oodle routes mentioned by the repo, none bundled:
- `oo2core_3_win64.dll` (proprietary RAD). Required by v4nguard `tiger-pkg` (MIT), which upstream
  used with version key `d1_roi` on this exact build (`notes/tiger-pkg-56578.md`). The DLL was removed
  from repo history on 2026-10-26 (`THIRD_PARTY_NOTICES.md`).
- `scripts/d1_pkg.py:55-60` states D1 PS4 blocks start with `0xB7`, an older Oodle framing "no
  open-source decoder is known to handle".
- `scripts/oodle_pe_shim.c` (10 KB): a PE loader shim for the DLL on non-Windows [READ header only].

### 3.3 Other package/content code

| Tool | Path | Handles | Notes |
|---|---|---|---|
| PS3 Tiger reader | `scripts/d1_pkg.py` (40 KB, Python) | v24 **big-endian, PS3 only** | Rejects local files: `package version 6144, expected 24` [RAN]. Has `strings`, `bubbles`, `groups`, `named`, `locate`, `scan` with PS3 tag layouts; useful as a layout reference only. |
| Manifest generator | `crates/d1-pkg/src/manifest.rs` | CDN manifest protobuf from headers | Server-side concern; irrelevant to a native runtime. |
| Header audit | `crates/d1-pkg/src/bin/d1-pkg-header-audit.rs` | per-package table + block probe | 2 tests pass [RAN]. |
| Content tables | `crates/d1-oracle/src/{content_tables,item_index,art_arrangement,vendor_sales,activity_modes}.rs` | investment items, art arrangements, vendor sales, activity modes | Need eboot + packages. Layouts partly from Blam Network gibbon (MIT). Not run. |
| World/bubble tables | `tools/ps4_setup/d1-world-table.py`, `d1-worlds.mjs` | scenario, slice sets, sensor clients | Needs Blam tiger + private inputs. Not run. |
| Charm probe | `tools/charm_probe/` (C#, **GPL-3.0-or-later**) | named tags, activities/bubbles, 8,609 items via MontagueM Charm | Needs .NET 7 + Charm checkout. Not run. |

Entry types the repo can decode to something meaningful: investment item definitions, art-arrangement
indices, vendor sale rows, activity/mode tables, world/bubble/sensor identifiers. **Not** textures,
geometry, materials, animation, audio banks, or localized string tables on PS4.

---

## 4. Build identifiers (task 3b)

| Identifier | Meaning | Where |
|---|---|---|
| CUSA00219 | PS4 title id, the active target (401 mentions) | `README.md:34` |
| CUSA00568 | other PS4 region id, mentioned 4 times | notes |
| BLES01857 | PS3 EU, retained route, version 01.24 (904 mentions) | `docs/STATUS.md:11` |
| 01.33 | PS4 package version of the final patch (param.sfo VERSION) | `ps4/capture-rig/builds.json` |
| `56578.17.04.12.1251.evil` | executable build of 01.33; default target | `builds.json`, `ps4/README.md:3` |
| eboot.elf sha256 `672f0341...0833`, 29,249,016 bytes | decrypted 56578 ELF every eboot tool pins | `builds.json` |
| eboot.bin sha256 `ebee5df2...2a02`, 29,276,248 bytes | 56578 launch file | `builds.json` |
| 01.29 / `52553.16.09.28.1551.evil` | address reference build; sha256 `7271fcb9...7954` | `builds.json` |
| 51539 | Xbox 360 live-capture build (private captures) | `docs/STATUS.md:35` |
| 41375 / 41345 (2014) | older script/table sources | notes |
| 2.6.0.2 | appears only as a patch-notes citation range; never tied to a build in code | `notes/ps4-56578-research-record-2026-11-05.md:80` |

The repo never states "2.6.0.2 = 01.33 = 56578". The local packages' newest build string is 56578 and
the manifest digest matches upstream's 56578 estate, so the data is the same content generation.

Note `builds.json` still says `addresses_valid: false` for 56578, while 56578 addresses clearly exist
in code (`oodle.rs:90-95`, `ps4/patches/CUSA00219-56578-*.xml`, `tools/ps4_setup/d1-56578-*.patch`).
The registry flag is stale relative to the code.

**Tied to a specific eboot build (fixed addresses/offsets):**
- `ps4/patches/*.xml` — shadPS4 byte patches at absolute addresses (e.g. `CUSA00219-56578-job-helper-guard.xml`, address `4FAAE7`).
- `d1-oracle` — every codec is a call into the eboot by address; Oodle table keyed by SHA-256.
- `d1-rsat` — native encoder, but loads descriptors from the owned eboot at start-up (`crates/d1-rsat/src/lib.rs:22-24`).
- `d1-eboot`, `d1-live`, `d1-replay`, `d1-scope`, `ps4/ghidra/*`, `ps4/capture-rig/*probe-sites.json`, `tools/ps4_setup/d1-*probe*.py`, `d1_rtti.py`, `notes/eboot-addresses.md` (PS3 01.00 PPC addresses).
- `d1-bap`, `d1-responder`, `d1-activity-host` — wire formats are stable in principle, but the sources
  carry hundreds of address-derived constants and schema tags (`d1-bap/src/lib.rs` 325 hex address-like
  literals, `d1-responder/src/main.rs` 236) and 56578-specific type ids, incident ids, unlock ordinals.
- `ps4/fixtures/56578/**` — served objects and sensor lists encoded for 56578.

**Build-independent:**
- `d1-pkg` container format (verified here across package builds 41345 through 56578).
- `d1-build`, `d1-run`, `d1`, `d1-trace`, `d1-observe` (run-artifact tooling).
- `shadnet-*` (PSN replacement; tied to shadPS4's protocol, not the game build).
- `d1-mp`, `d1-loadout` (pure state machines / manifest queries).

---

## 5. Rust workspace (task 3c)

`ps4/d1-server/Cargo.toml`, 19 members, about 160k lines of Rust. GPL-2.0-or-later.

| Crate | Lines | Role |
|---|---|---|
| `d1-pkg` | 3.7k | `.pkg` container reader, CDN manifest generator, platform/recovery bins |
| `d1-build` | 0.2k | build registry (`builds.json`, `D1_BUILD`) |
| `d1-eboot` | 10k | static analysis of the eboot: segments, relocations, xrefs, RTTI, RSAT descriptors |
| `d1-oracle` | 20k | runs the client's codecs under Unicorn: RSAT object/message codecs, Oodle, content tables |
| `d1-rsat` | 4k | native Rust reimplementation of the RSAT encoder/decoder, checked against the oracle |
| `d1-bap` | 12k | BAP (Bungie/Demonware) wire codec: framing, investment ops, matchmaking, character lifecycle |
| `d1-responder` | 23k | HTTP/TLS sign-on, BAP services: account, characters, inventory, vendors, bounties, progression, director, player store (persistence), rewards tables |
| `d1-activity-host` | 38k | activity host: world tables, sensor lists, mission step schedules, script bridge, public instances, PvP, encounter framework, scoreboard |
| `d1-mp` | 3.3k | fireteams, matchmaking, platform sessions as pure state machines |
| `shadnet-proto/-wire/-server` | 6.2k | shadNet (PSN replacement) protobuf, framing, server |
| `d1-loadout`, `d1-forge` | 4.5k | loadout model over Bungie's manifest; egui editor |
| `d1`, `d1-run` | 3k | run-directory inspection and diffing |
| `d1-harness` | 5.6k | two-instance lab layout/preflight (Linux only) |
| `d1-live`, `d1-replay` | 16.8k | `/proc/<pid>/mem` + ptrace watchpoints; memory snapshot replay under Unicorn (Linux only) |
| `d1-scope` (not a member) | 12.9k | live state sampler UI |

Standalone: `ps4/d1-trace` (four-stream trace viewer, egui) and `ps4/d1-observe` (protocol timeline debugger).

Persistence: `d1-responder/src/player_store.rs` (190 KB) and `store.rs`, behind `D1_STORE=1`;
character persistence across restarts is stated as unverified (`docs/STATUS.md:27,29`).

---

## 6. Mission and gameplay logic (task 3d)

There is **no gameplay simulation** in the repo. Combat, AI, physics, animation and scripting effects
all execute inside the retail client. `docs/COVERAGE.md:167`: "Combat runs on the clients."

What exists, all server-side:

| Form | Path | Content |
|---|---|---|
| Step schedules (data) | `ps4/fixtures/56578/mission/agr-steps-*.txt`, `cine-*-steps.txt` | Ordered "serve this sensor list when incident/trigger/slice/timeout" rows for activities 164, 165, 167, 186 |
| Sensor lists (data) | `ps4/fixtures/56578/mission/*.txt`, `public/*.txt` | `GROUP KIND INDEX has_a has_b [TAG HEX]` rows with opaque hex state blobs in the client's RSAT encoding |
| World tables (data, generated) | `ps4/fixtures/56578/worlds/` | 224 worlds, slice sets, insertion points, 653 activity bindings; identifiers only |
| Activity definitions (data) | `ps4/fixtures/56578/activities/` | strike/raid/arena/Crucible definitions, labelled by evidence class (verified/capture/community/placeholder) |
| Host logic (code) | `crates/d1-activity-host/src/state.rs` (211 KB), `script_bridge.rs` (334 KB), `encounter_framework.rs`, `pvp*.rs` | Drives schedules from client reports; bridges to the script sidecar |
| Script sidecar (code) | `tools/script-host/` (Node 22) | Runs Bungie's mission scripts on Blam Network's BullShcript VM (MIT). The scripts themselves (Fukugen Daihon) are **unlicensed, external, not in the repo** (`THIRD_PARTY.md`, `ps4/design/licensing.md` rule 2) |
| Reward/vendor/progression tables (data) | `crates/d1-responder/data/social/`, `src/rewards/tables/`, `ps4/fixtures/56578/progression/` | Derived from Bungie's API manifest via DIM's archive and community guides |
| PS3 stand-in (data + Python) | `missions/a_guardian_rises.json`, `missions/routes/*.json`, `server/mission_script.py`, `server/bap_server.py` (179 KB) | Earlier PS3 01.24 experiments; routes are pad-walk waypoints |

Usable by a standalone engine: the *identifier* tables (activity index to world, slice sets,
incident names, item/vendor/progression numbers) as reference data, and the documented ordering of
mission phases. The sensor-list payloads are wire blobs for the retail client and have no meaning
without the client's RSAT schemas. Rule logic amounts to "when the client reports X, send list Y".

Observed in-game state upstream claims [READ `docs/STATUS.md`]: A Guardian Rises playable in two
halves, Tower North loads, one vendor purchase, three cinematics, Restoration start and end. Complete
game not playable. No single run has played the first mission start to finish.

---

## 7. Emulator integration and diagnostics (task 3e)

- Emulator: a separate fork, `p3n1cillin/d1reimagined-shadps4` branch `d1`, **not in this repo**.
  Patches against shadPS4 0.19.0 live in `tools/ps4_setup/shadps4-0.19.0-*.patch` (texture cache,
  flip rate, local IP, mouse) [READ names/sizes].
- Client byte patches: `ps4/patches/CUSA00219-*.xml` (16 files), shadPS4 patch XML at absolute addresses.
- PS3 route: `patches/rpcs3-*.patch` (28 files, GPL-2.0-only context), `scripts/rpcs3_*.py`.
- Launch/drive: `tools/ps4_setup/Start-D1ContainedBoot.ps1`, `d1-agr-run.ps1`, `d1-full-game.ps1`,
  `lab/tower-route/ending-run.ps1`; pad injection `d1-pad.ps1`, `ps4/capture-rig/virtual-pad.py`.
- Runtime observation: `tools/ps4_setup/d1-winguest.py` (Windows guest memory reader),
  `d1-watchwrite.py`, `d1-world-probe.py`, `d1_squad_tracking.py`; Linux `d1-live` (ptrace hardware
  watchpoints), `d1-replay`, `d1-scope`; offline `d1-trace`, `d1-observe`; Ghidra headless scripts in
  `ps4/ghidra/` (project and decompilation never shipped).
- None of this was run. The task rules prohibit driving an emulator or starting services.

---

## 8. Repo map (task 2)

| Dir | Tracked files | Language | Contents | State |
|---|---|---|---|---|
| `ps4/` | 724 | Rust, Python, bash, Java | Active PS4 tree: `d1-server` workspace, `d1-trace`, `d1-observe`, `capture-rig` (generators, probes), `design/` (2 MB of RE docs), `fixtures/56578`, `ghidra/`, `patches/`, `profiles/`, `status/` | Active |
| `tools/` | 199 | Python, PowerShell, Node, C#, Rust | `ps4_setup` (lab launchers, probes, table generators), `script-host`, `charm_probe`, `rewards_tables`, `rsat_crosscheck`, `content_capture` | Active |
| `server/` | 46 | Python | PS3 loopback stand-ins: DNS sinkhole, SSLv3, sign-on, lobby, BAP, STUN, player DB | Retained, tests pass |
| `scripts/` | 147 | Python, PowerShell, C | PS3/RPCS3 analysis and run control; `d1_pkg.py` PS3 reader; `d1_eboot*.py` | Retained, tests pass |
| `missions/` | 15 | JSON | PS3 mission stand-in script, Tower NPCs, walk routes | Retained |
| `patches/` | 29 | diff | RPCS3 patches + one Charm patch | Retained |
| `tests/` | 34 | Python, one .mjs | Regression tests for `tools/ps4_setup` and repo hygiene | Active |
| `data/` | 33 | text/JSON | PS3 schemas, logs, update diffs, SHA256SUMS, package name list; no game files | Static snapshot |
| `notes/` | 182 | Markdown | Dated research journals (PS3 and PS4), address indexes | Active |
| `docs/` | 11 | Markdown | STATUS, COVERAGE, ARCHITECTURE, GETTING-STARTED, GLOSSARY | Current to 12 Nov 2026 |
| `lab/` | 4,955 | mixed | `history/` (imported lab journals, checkpoints) and `tower-route/` (unattended run scripts) | Archive + active scripts |

---

## 9. Licence (task 5)

[READ] `README.md:117-124`, `LICENSE` (GPL v2 text), `COPYRIGHT.md`, `THIRD_PARTY_NOTICES.md`,
`ps4/design/licensing.md`, `ps4/d1-server/LICENSE`, `ps4/d1-server/ATTRIBUTION.md`.

- `ps4/`, `tools/`, `lab/`, `tests/`: **GPL-2.0-or-later** by SPDX header (495 headers found).
- Files without a header in `server/`, `scripts/`, `missions/`, `patches/`: **GPL-2.0-only** by the root default.
- `tools/charm_probe/*`: **GPL-3.0-or-later** (links Charm).
- `d1-oracle` and everything depending on it link `unicorn-engine` (GPL-2.0, with QEMU).
- `shadnet.proto` is vendored from shadPS4 (GPL-2.0-or-later).
- Copyright holders: "D1 Reimagined" and "Destiny 1 Preservation Project" (aknumbers). No CLA, no dual licence.
- External inputs with their own terms: Fukugen Daihon scripts (no licence, all rights reserved),
  cryptarch-guide (GPL-3.0) numbers, Bungie manifest data, Blam Network packages (MIT).

Implications for the C++/D3D12 runtime (not legal advice):

| Use | Consequence |
|---|---|
| Run `d1-pkg.exe` / `d1-oracle.exe` as separate processes (offline bake, verification) | No effect on the runtime's licence. If you redistribute the binaries, ship GPL text and corresponding source. |
| Link `d1-pkg` (static lib, FFI) into the runtime, or port its code line by line to C++ | The runtime becomes a derivative work and must be distributed under GPL-2.0-or-later (or GPL-3.0), with full source. Notices and attribution preserved. |
| Reimplement the container format from the documented layout | Format facts (offsets, bit fields) are not copyrightable expression in most jurisdictions; an independent C++ reader written from a spec is the clean route. The same layout is published under MIT in v4nguard `tiger-pkg`, which is a safer reference to cite. |
| Reuse fixtures/tables under `ps4/fixtures`, `d1-responder/data` | GPL for the project's arrangement; underlying numbers are Bungie's data. Treat as reference. |
| Anything from Fukugen Daihon | No licence. Do not copy. |

The GPL grants nothing over game assets, the eboot, or Oodle.

---

## 10. Component table

Status key: verified-by-test = tests ran here and exercise real logic; builds-untested = compiled here
but its meaningful tests need private inputs; partial / experimental / mock / broken as labelled.

| Component | Path | Language | Status | Build-specific? | Reuse | Required work |
|---|---|---|---|---|---|---|
| Tiger `.pkg` container reader | `ps4/d1-server/crates/d1-pkg/src/lib.rs` | Rust | verified-by-test, and run on the full local estate (2,105 pkgs, 964,151 blocks OK) | No | A as a separate tool; B if ported | Use the CLI for verification now. For the runtime, write an independent C++ reader (GPL otherwise). Add type/subtype decoding of `u04`. |
| `d1-pkg` CLI | `crates/d1-pkg/src/bin/d1-pkg.rs` | Rust | verified (ran `info/blocks/entries/stats/verify/manifest`) | `controls` goldens are 01.29-only | A | Always pass `--dir`. Ignore `controls` failure on 56578. |
| CDN manifest generator | `crates/d1-pkg/src/manifest.rs` | Rust | verified-by-test; digest matched upstream's 56578 value | Partly (cap, goldens) | D | None; server concern. |
| Oodle via eboot under Unicorn | `crates/d1-oracle/src/oodle.rs`, `harness.rs` | Rust + unicorn (GPL-2.0) | builds-untested (compiled; refused without eboot) | **Yes**, SHA-256-keyed addresses for 01.29 and 56578 | A as an offline oracle tool; D for runtime | Supply decrypted 56578 `eboot.elf` matching `672f0341...`. Too slow for bulk use; no in-process option without GPL. |
| Content table exporters | `crates/d1-oracle/src/{item_index,art_arrangement,vendor_sales,activity_modes,content_tables}.rs` | Rust | builds-untested | Yes (56578 layouts) | C | Needs eboot. Reference for investment tag layouts. |
| RSAT oracle codecs | `crates/d1-oracle/src/*` | Rust | builds-untested (106 pass, mostly gated) | Yes | D | Network wire format; not needed offline. |
| Native RSAT codec | `crates/d1-rsat` | Rust | builds-untested (40 pass, 32 early-return sites) | Yes (reads eboot descriptors) | D | As above. |
| BAP wire codec | `crates/d1-bap` | Rust | verified-by-test (206) | Largely no; constants from 56578 | C | Only relevant if emulating services. |
| Responder (account, inventory, vendors, progression, store) | `crates/d1-responder` | Rust | partial; unit tests pass (225), most systems "unit only" per COVERAGE | Yes | C | Mine the reward/vendor/progression tables as reference data. |
| Activity host | `crates/d1-activity-host` | Rust | partial/experimental; 392 pass, 72 early-return sites | Yes | C | Mission phase ordering and identifiers as reference; no engine logic. |
| Multiplayer state machines | `crates/d1-mp` | Rust | verified-by-test (39) | No | D | None. |
| shadNet server | `crates/shadnet-*` | Rust | verified-by-test (77) | No (emulator-specific) | D | None. |
| Eboot static analysis | `crates/d1-eboot` | Rust | builds-untested (41 pass; goldens need private fixtures) | Yes | C | Useful if RE of the eboot is planned; needs the ELF. |
| Live/replay/harness/scope | `crates/d1-live`, `d1-replay`, `d1-harness`, `d1-scope` | Rust | **broken on Windows** (Linux-only APIs) | Yes | D | None. |
| Trace viewer | `ps4/d1-trace` | Rust | verified-by-test (124, headless) | No | D | None. |
| Protocol timeline debugger | `ps4/d1-observe` | Rust | not built here | No | D | None. |
| PS3 Tiger reader | `scripts/d1_pkg.py` | Python | verified-by-test for PS3; rejects PS4 files (ran) | PS3 big-endian only | C | Reference for tag layouts (strings, bubbles, groups); would need LE port and the Oodle DLL. |
| Oodle DLL shim | `scripts/oodle_pe_shim.c` | C | not built | Needs `oo2core_3_win64.dll` | C | Proprietary DLL required. |
| Charm probe | `tools/charm_probe` | C# (GPL-3.0) | not built (needs .NET 7 + Charm) | 56578 | C | Separate process only. Names tags, activities, items. |
| Mission script sidecar | `tools/script-host` | Node | partial; 20 tests pass, 3 suites skipped | 56578 | C | Needs BullShcript (MIT) and unlicensed scripts. BullShcript itself is the reusable part, upstream of this repo. |
| Mission fixtures | `ps4/fixtures/56578/mission`, `worlds`, `activities`, `scripts` | text/TSV/JSON | experimental; partly placeholder/community | Yes | C | Identifier and ordering reference. |
| Reward/vendor/progression tables | `crates/d1-responder/data/social`, `src/rewards/tables`, `ps4/fixtures/56578/progression` | TSV | partial; evidence class labelled per row | Mostly no (API manifest hashes) | B | Re-derive from Bungie's manifest directly for clean provenance. |
| shadPS4 client patches | `ps4/patches/*.xml`, `tools/ps4_setup/shadps4-*.patch` | XML, diff | experimental | **Yes**, absolute addresses | D | None. |
| RPCS3 patches and PS3 server | `patches/`, `server/`, `scripts/rpcs3_*` | diff, Python | retained, mock services; tests pass (225 + 249) | PS3 01.24 | D | None. |
| Lab launch/drive/probe tooling | `tools/ps4_setup/*`, `lab/tower-route` | PowerShell, Python | experimental; not run | Yes | D | None. |
| Design and research docs | `ps4/design/*.md`, `notes/*.md` | Markdown | n/a | Mixed | C | `ps4/design/content-and-packages.md` (85 KB) and `items-and-gear.md` are worth reading for tag/content structure. |

---

## 11. Surprises and risks

1. The README's own workspace test command does not compile on Windows (three Linux-only crates).
   Upstream CI only covers Linux for the workspace.
2. Rust tests that need game inputs pass silently instead of reporting a skip, so green counts
   overstate coverage on a machine without the eboot.
3. `builds.json` marks 56578 `addresses_valid: false` while 56578 addresses are in use throughout.
4. `d1-pkg controls` fails on a correct 56578 estate because its goldens are 01.29.
5. `d1-pkg` labels header word0 "magic" and word1 "version"; they are format version 24 and platform 7.
6. Unicorn (GPL-2.0, QEMU) compiled on MSVC using only pip-installed cmake/libclang/ninja.
7. The mission "logic" depends on unlicensed third-party script restorations that upstream itself
   cannot redistribute.
8. The repo contains 4,955 files of imported lab history, including agent checkpoint JSON; signal is in
   `ps4/`, `tools/`, `docs/`, `notes/ps4-56578-*`.

## 12. Not done

- No block was decompressed and no entry payload was inspected: no eboot available, no Oodle DLL.
- `d1-observe`, `d1-scope`, `charm_probe`, BullShcript-dependent Node suites, `private-fixtures`
  eboot goldens: not built or not run.
- No emulator, server or network service was started.
- Design docs under `ps4/design/` (about 2 MB) were sampled, not read in full.
