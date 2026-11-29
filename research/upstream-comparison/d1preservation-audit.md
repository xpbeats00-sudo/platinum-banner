# d1preservation upstream audit

- Repo: `C:\Platinum Banner\third_party\d1preservation` (GitLab aknumbers/d1preservation), commit `59ffd07`, single squashed commit, 423 tracked files.
- Comparison repo: `C:\Platinum Banner\third_party\d1reimagined-source`, commit `834bbbb` (6,411 tracked files). Read only; no cargo run there.
- Audit date: 2026-11-29. Host: Windows 11, Rust stable-msvc, Python 3.15.2.
- Every statement below is marked **RAN** (executed here) or **READ** (source/doc reading only). Nothing in this report was verified against real game data: no eboot and no `.pkg` files were available to the audit.

---

## 1. Headline findings

1. **The repo targets a different build from yours.** Everything is pinned to PS4 `CUSA00219` app version **01.29** (Bungie 2.4.1, content build `52553`, decrypted eboot sha256 `7271fcb9...7954`). It is not the final update. D1 Reimagined states the final PS4 build is `56578` (app 1.33, `56578.17.04.12.1251.evil`). The string "2.6.0.2" does not occur anywhere in d1preservation.
2. **It is a server-emulation project, not a native-runtime project.** The game still runs as the original PS4 eboot inside shadPS4 on Linux. There is no renderer, no asset decoder beyond the package container, and no gameplay code.
3. **The one directly relevant asset for a native port is the Tiger content-package container reader** (`d1-server/crates/d1-pkg`, about 2,100 lines of Rust plus `design/content-and-packages.md`). It is build-independent in code, documented for container version 7, and its pure-logic tests pass here. It does not decompress: Oodle decoding is done by executing the 01.29 eboot's own decoder under Unicorn at three hardcoded addresses.
4. **Licence:** no top-level LICENSE. `d1-server/LICENSE` is GPL-2.0 text; all Cargo manifests declare `GPL-2.0-or-later`; most source files carry SPDX headers. Docs are explicitly left outside the licence decision. Details in section 7.
5. **Whole-workspace build fails on Windows** as instructed. With per-crate builds and venv-provided tools, 13 of 17 crates plus both standalone trees built; 4 are Linux-only.
6. **D1 Reimagined contains almost all of it** under `ps4/` (341 common paths, 264 byte-identical blobs). What is unique to d1preservation is mainly binary/JSON fixtures, test fixtures, ghidra lists/structs, `CLAUDE.md`, and `status/cfw-console.md`.

---

## 2. Top-level map

| Dir | Contents | Language | State |
|---|---|---|---|
| `d1-server/` | Cargo workspace, 16 member crates + nested standalone `crates/d1-scope`; `proto/` (vendored shadNet schema); `LICENSE`; `ATTRIBUTION.md`; `signon.bin` (43-byte sample) | Rust (~100k lines) | Active. Partly Linux-only. |
| `d1-trace/` | Standalone crate, 3 bins: `d1-trace` (run viewer), `d1-dash` (live), `d1-ghost` (gated poke console) | Rust + egui | Builds and tests pass on Windows (RAN) |
| `d1-observe/` | Standalone crate: replay-first BAP conversation debugger; 5 JSONL fixtures | Rust + egui | Builds and tests pass on Windows (RAN) |
| `capture-rig/` | 46 Python scripts, ~12 shell launchers, `oodle/` Unicorn harness, 60+ `.bin` fixtures, `surfaces/*.toml`, `testdata/`, `CFW-DUMP-RUNBOOK.md` | Python, Bash | Operational on the authors' Linux box; Python being retired into Rust |
| `design/` | 28 docs, ~1.6 MB: 15 thematic references + frontier docs | Markdown | Current as of 2026-08-11; each has a "Dead claims" section |
| `status/` | 8 docs: MAP, TODO (150 KB), ROADMAP, LESSONS, server, shadps4, harness, cfw-console | Markdown | Current as of 2026-08-11 |
| `ghidra/` | 5 Ghidra Java scripts, driver `d1-ghidra.sh`, `gen-structs.py`, address lists (47,306 function starts), `structs/d1-structs.tsv` | Java, Bash, Python | Needs Ghidra 12.1.2 + JDK 21 + the 01.29 eboot; not run |
| `patches/` | 11 shadPS4 XML patches, all `CUSA00219` AppVer 01.29 | XML | Address-pinned to one eboot |
| `loadouts/` | 4 JSON loadouts (3 Year-1 Vault of Glass sets + test) | JSON | Data; consumed by `d1-loadout` |

Root docs: `README.md`, `CLAUDE.md` (operator manual), `BOOTSTRAP.md` (clone-to-run procedure), `CONTRIBUTING.md`.

Project scope, from `status/MAP.md:18-23`: a vertical slice, "one fixed roster entering an Elimination session", not patrol, raids or story. State claimed at `README.md:13-16`: a rendered Guardian stands in `pvp_moonbase` (activity 407), partly on synthetic memory pokes and two in-memory code patches (`CLAUDE.md:40-41`).

---

## 3a. Tiger package (`.pkg`) research

### What exists

| Item | Path | Notes |
|---|---|---|
| Container reader (library) | `d1-server/crates/d1-pkg/src/lib.rs` (738 lines) | Header, entry/block/symbol tables, tag math, generation-chain resolution, SHA-1 table and block checks |
| CDN content-manifest generator | `d1-server/crates/d1-pkg/src/manifest.rs` (935 lines) | Emits the protobuf manifest the client fetches; server-side concern |
| CLI | `d1-server/crates/d1-pkg/src/bin/d1-pkg.rs` (444 lines) | `info`, `blocks`, `entries`, `extract-block`, `verify-plain`, `verify`, `stats`, `manifest`, `controls` |
| Format documentation | `design/content-and-packages.md` (88 KB) | Sections 1 (registration), 2 (container), 3 (content inventories), 4 (manifest gate) |
| Oodle decode (Rust) | `d1-server/crates/d1-oracle/src/oodle.rs` (609 lines) | Runs the eboot's decoder under Unicorn |
| Oodle decode (Python, frozen) | `capture-rig/oodle/*.py`, `capture-rig/oodle/README.md` | Original harness; "Do not extend" |
| Item content index | `d1-server/crates/d1-oracle/src/item_index.rs`, `art_arrangement.rs` | Derive tables from investment packages |
| PS4 application package (`\x7fCNT`) metadata reader | `capture-rig/pkg-metadata.py` | Different format: Sony's outer PKG. Reads `param.sfo`, entry table; cannot decrypt (`pkg-metadata.py:7-19`) |

### Format as documented (READ)

- Header `0x140` bytes at offset 0: magic `0x0018` (u16), **format version 7**, package id at `0x04`, GUID `0x08`, build timestamp `0x10`, content build `0x18`, revision `0x1c`, generation `0x20`, locale `0x22`, build string `0x24`, three `{count, offset, sha1[20]}` table descriptors at `0xb4` / `0xd0` / `0xec`, total size `0x13c` (`design/content-and-packages.md:295-333`; code at `d1-pkg/src/lib.rs:184-211`).
- RSA-2048 signature at file offset `0x800` over SHA-256 of the header (`content-and-packages.md:348-360`). Structure confirmed by the authors; RSA itself "was not evaluated".
- Layout: symbol table at `0x1000` (0x44-byte records), entry table (0x10), block table (0x20), payload; all `0x800`-aligned (`:362-377`).
- Entry: `class_tag`, `u04` (unknown), packed 64-bit `loc` = block index (14 bits), offset in 16-byte units (14 bits), size (30 bits) (`:379-398`; `lib.rs:103-124`).
- Block: file offset, stored size, owning generation, flags (bit 0 = Oodle-compressed), SHA-1 of **stored** bytes (`:400-409`).
- Tag: `0x80000000 | ((pkg_id + 0x400) & 0x3FFF) << 13 | (index & 0x1FFF)` (`:420-433`; `lib.rs:75-87`).
- Generation chain: each `_N` file restates full tables but block records name the generation whose file holds the bytes, so all generations must be present (`:479-498`). Locale ids 0-7 (`:335-341`).
- Decompressed block is at most `0x40000`; terminate on input exhaustion (`lib.rs:33-44`).
- Compression is Oodle 1.x era (LZH / LZHLW / LZNIB), 76% of blocks; the authors state no public decoder covers it (`content-and-packages.md:517-527`).
- Content inventories: 1,647 files, 4,713,258 entries, 1,114 distinct symbol names; `shared_manifest_0430/0431/0432` record layout; 33 PvP map slugs; investment package census (`:561-702`).
- Declared unknowns: header `0xa4`/`0xa8`, entry `u04`, header `0x06`, package ids 0/1 class registry (`:529-549`).

### What is NOT there (READ)

- No decoding of any resource type inside a package: no textures, meshes, materials, maps, audio banks, strings, or tag-class layouts. Section 3.3 says the rule distinguishing class tags from bare hashes "is not established". The only payload-level structures are the shared-manifest record header and the observation that `globals_pvp_016b` entries are RIFF/WAVE.
- No name hashing for content (the doc warns "do not assume FNV", `:743`).
- No native Oodle decoder.
- No Kaitai grammar; `design/format-description.md` records the decision and says none was written.

### Coverage and confidence

- Platform/build covered: PS4, 01.29 only, container version 7, content builds 41345 / 46419 / 51854 / 52553. No PS3/Xbox, no later PS4 patch.
- The authors mark the container `[C]` (confirmed) with seven cross-checks at 1647/1647 files (`:457-467`). **I could not reproduce any of that**: all estate tests need a private dump.
- **RAN:** `cargo test -p d1-pkg` gives 18 passed, 0 failed. Of the 18, 8 return early when `dumps/patch-01.29-CUSA00219/packages` is absent (3 in `lib.rs:683-728`, 5 in `manifest.rs`), so 10 exercised real logic (tag math, entry unpacking, manifest encoding on synthetic rows). `d1-pkg controls` exits 2: "estate readable ... cannot find the path".
- Applicability to your 2.6.0.2 data: **unknown**. The reader does not check magic or version, so it will not refuse a different container version; it would mis-parse silently. D1 Reimagined's credits say build 56578 packages are read with tiger-pkg's `d1_roi` version and that its own `scripts/d1_pkg.py` follows tiger-pkg's `d1_legacy` layout, which suggests the downstream project did not rely solely on this crate for the final build.

### PS4 eboot research (READ)

- `design/eboot-map.md` (hand address book, 164 addresses), `design/instruments-static.md`, `design/ghidra-bringup.md`, `design/diagnostic-catalogue.md` (generated), crate `d1-eboot` (segments, relocations, RTTI, xref, field-xref, descriptor walker, state-ladder extraction).
- Address convention `file_offset = vaddr + 0x4000` for text (`eboot-map.md:27-30`).
- Claimed 14,676 of 35,834 functions named from RTTI, `__FILE__` literals and strings. The generated atlas TSVs are gitignored and absent.

---

## 3b. Build identifiers and build dependence

| Identifier | Value | Where |
|---|---|---|
| Title id | `CUSA00219` (US, `UP0002`) | `BOOTSTRAP.md:25`; 83 files |
| App version | `01.29` | `BOOTSTRAP.md:26`; 116 files |
| Bungie version | 2.4.1, 18 Oct 2016 (`c_date 20161010`) | `status/MAP.md:87`, `d1-loadout/src/era.rs:152` |
| Eboot sha256 | `7271fcb926401df8defb126cb8eb2b247134138b81e401bbacb2ab60791b7954` | `d1-eboot/src/image.rs:54-55`; length 29,148,264 at `:56` |
| Executable build string | `52553.16.09.28.1551.evil` | `d1-responder/src/main.rs:439`, `d1-server/signon.bin` |
| Content version | `52553-6-2940354` | `design/signon-and-entitlement.md:711` |
| Version string | `evil tiger_final release orbis 52553.16.09.28.1551.evil` | `design/content-and-packages.md:1056` |
| Other versions mentioned | 01.00 base (dumped), 01.33 (considered, not targeted), `CUSA00568` EU (declared wrong target) | `status/MAP.md:87-91`, `capture-rig/pkg-metadata.py:55-66` |
| Era boundary | Hotfix 2.5.0.2, 14 Feb 2017 | `status/MAP.md:22` |
| Console firmware | 10.01 CFW, ceiling 13.00 | `status/cfw-console.md` |

One discrepancy inside the repo: `design/signon-and-entitlement.md:1190` calls the final live state "Age of Triumph, 2.9.x".

**Hard-pinned to the 01.29 eboot (fixed addresses or sha256 gate):**

- `patches/*.xml` (all 11; `AppVer` must equal "01.29").
- `ghidra/` (address lists, struct applies).
- `d1-eboot` controls and tests (sha256 and length asserted).
- `d1-oracle` (Unicorn call sites, Oodle addresses `0x1267120`, `0x12671A0`, `0x12672E0` at `oodle.rs:60-64`), hence `d1-activity-host`'s schema codec, which calls into it.
- `d1-bap/src/derive.rs` and `tables.rs` (constants re-derived from the pinned eboot).
- `d1-live`, `d1-replay`, `d1-scope`, `capture-rig/d1guest.py`, `capture-rig/surfaces/registry.toml` (`eboot_sha256` at `:106`), probe-site JSONs, `launch_knowledge.json`.
- `d1-trace` probe decode (build gate string at `dash/probe.rs:246`).
- `d1::crash` symbolizer.

**Build-independent in code, but only validated on 01.29:**

- `d1-pkg` container reader (default dump path is the only pin; `--dir` overrides).
- `d1-bap` envelope / handshake / AES-128-GCM framing and message structs (wire constants were derived from 01.29 and may differ on another build).
- `shadnet-wire`, `shadnet-proto`, `shadnet-server` (emulator-facing, not game-facing).
- `d1-run`, `d1-observe`, `d1-loadout` (uses Bungie's 2020 API manifest, not the eboot).
- Prose descriptions of wire formats in `design/bap-transport.md`, `signon-and-entitlement.md`, `queuez-replication.md`, `activity-host.md`.

---

## 3c. Rust workspace (`d1-server`)

| Crate | Role (READ) |
|---|---|
| `shadnet-wire` | shadNet packet framing and enums, mirrored from shadPS4's client |
| `shadnet-proto` | prost-generated types from vendored `proto/shadnet.proto` |
| `shadnet-server` | NP identity server on port 31313, Matching2 rooms (off by default) |
| `d1-responder` | The answering surface: PSN OAuth, `/SignOn`, CDN manifest, WebAPI, crash upload, BAP TCP endpoint (5,011-line `main.rs`) |
| `d1-bap` | Single home of BAP wire code: envelope, secure hello, 58 message ids, character lifecycle, matchmaking, session params |
| `d1-activity-host` | Activity Host service: 49 message types, join, entities, reservations, lease, sensor phase push |
| `d1-oracle` | Runs the client's own RSAT codecs and Oodle decoder under Unicorn to build characters, profiles, inventory, rosters, AH frames |
| `d1-pkg` | Content package reader and manifest generator |
| `d1-eboot` | Static analysis of the eboot image |
| `d1-replay` | Snapshot live memory, re-execute client functions offline |
| `d1-live` | ptrace hardware watchpoints and `/proc/<pid>/mem` reads on the emulator process |
| `d1-scope` (own workspace) | Sampler + UI over `d1-live` |
| `d1-harness` | uinput virtual pad, preflight, process control |
| `d1-run`, `d1` | Run ledger, gate checks, crash harvest, CLI |
| `d1-loadout`, `d1-forge` | Loadout model/validator (SQLite of Bungie manifest) and egui editor |

---

## 3d. Capture, observation, tracing: requirements

| Tool | Needs | Runnable here? |
|---|---|---|
| CFW dump (`capture-rig/CFW-DUMP-RUNBOOK.md`) | Jailbroken PS4 on firmware 10.00/10.01 (GoldHEN FTP), isolated network segment | No |
| Retail-console pcap lane | Current-firmware consoles; "awaiting hardware" (`status/MAP.md:42-43`) | No |
| `run-boot.sh`, `run-signon-experiment.sh`, `rig-mode.sh` | Linux: `unshare`, `nft`, `/dev/uinput`, shadPS4 build, decrypted dump | No (and out of scope: starts servers) |
| `d1-live`, `d1-scope`, `d1-replay`, `d1guest.py` | Linux ptrace / procfs on a running shadPS4 | No; do not compile on Windows (RAN) |
| Guest probe traces | A private shadPS4 fork with 16 uncommitted modified files, "not in this repository and not reproducible from it" (`BOOTSTRAP.md:326-332`) | No |
| `zeek-logs.py` | podman + pinned Zeek container | No |
| Ghidra scripts | Ghidra 12.1.2, JDK 21, ~48 GB heap, eboot | Not attempted |
| `d1-trace`, `d1-observe` | A `runs/<stamp>/` directory, or shipped JSONL fixtures | Build and unit tests yes (RAN); `d1-trace controls` exits 1 without `runs/` |
| `d1-oracle`, `d1-eboot`, `d1-pkg` CLIs | Decrypted 01.29 eboot / packages | Build yes; all real work needs private inputs |

---

## 3e. Mission and world-state research, fixtures

- **No mission scripting research.** The architecture doc states activity scripts, sensors and objectives are "cloud-side Lua, never shipped ... STRUCTURALLY IMPOSSIBLE TO RECOVER FROM THE CLIENT" (`design/architecture.md:179`, block B31), and names "the empty world" as a ceiling (`:1.8`). AH message types 38-40 (`script_state`, `script_event`) are listed as unknown (`design/activity-host.md:139-140`). This is why the project chose PvP.
- What exists adjacent to world state: the 38-state world-controller ladder and UI stage machine (`architecture.md` B17/B18); activity launch ladder and session parameters (`design/activity-launch.md`); unlock-flag plane and activity permission gates (`design/grants-and-unlocks.md`); Activity Host membership, global activity state (1,712 bytes, served as zeroes), sensor phase update (`design/activity-host.md`, `activity-lifetime-state.md`); player spawn chain (`design/player-in-world.md`); QueueZ replicated-object families (`design/queuez-replication.md`).
- Synthetic fixtures (tracked): `capture-rig/characters/*.bin` (7), `profiles/*.bin` (9), `inventory/*.bin` (13), `rosters*/` (14), `unlocks/unlocks-200-campaign.bin`; produced by `d1-oracle` through the client's own codec. `capture-rig/testdata/` (6 JSON/JSONL, labelled `synthetic-fixture`), `d1-observe/fixtures/` (5 JSONL), `d1-eboot/tests/fixtures/` (state-machine tables, descriptor walks), `d1-scope/tests/fixtures/`, `d1-run/testdata/gate-trace-excerpt.bin`, `loadouts/*.json`.
- Note: `CONTRIBUTING.md:48-49` forbids fixtures derived from game content, yet `d1-eboot/tests/fixtures/` holds text derived from the eboot (message catalogue, state-machine table). D1 Reimagined dropped these files.

---

## 4. Build and test results (all RAN on this machine)

Toolchain additions, all inside `C:\Platinum Banner\.venvs\d1p` (pip): `libclang 18.1.1`, `cmake 4.4.5`, `ninja 1.13.2`, `grpcio-tools` (protoc 35.1), `capstone`, `unicorn`, `pytest`. A `protoc.cmd` wrapper lives in the session scratchpad. `--locked` was added to every cargo call so `Cargo.lock` stayed untouched.

### 4.1 As instructed by `BOOTSTRAP.md:110`

| Command | Result |
|---|---|
| `cd d1-server && cargo build --release --locked` | **FAILED**, exit 101. `unicorn-engine-sys v2.1.5` build script: "Unable to find libclang" |
| `cd d1-server && cargo test --release --locked --no-fail-fast` | **FAILED**, exit 101. Same, plus `d1-live` 66 errors (`std::os::unix`, `libc::ptrace`, `mmap`, `waitpid`, signals) |
| `cd d1-observe && cargo build --release --locked` then `cargo test --release --locked` | Build OK. **11 passed, 0 failed** |
| `cd d1-trace && cargo build --release --locked` then `cargo test --release --locked` | Build OK. **123 passed, 0 failed** (114 unit + 9 end-to-end) |

### 4.2 Per crate (`cargo test --release --locked --no-fail-fast -p <crate>`)

This deviates from the repo's warning that `-p` builds differ from workspace builds; it was the only way to get results on Windows.

| Crate | Build | Passed | Failed | Notes |
|---|---|---|---|---|
| `d1-pkg` | OK | 18 | 0 | 8 of 18 return early without the dump (vacuous) |
| `d1-eboot` | OK | 57 | 0 | 47 printed `SKIP: pinned eboot not present` (vacuous); 10 real |
| `d1-bap` | OK | 161 | 0 | 10 skip lines printed under `--nocapture` (eboot-derived checks) |
| `d1-run` | OK | 18 | 0 | |
| `d1` | OK | 9 | 1 | `crash::tests::c_crash_pinned_real`: "could not locate the repository root (... capture-rig/ and runs/); set D1_REPO" |
| `d1-loadout` | OK | 25 | 0 | |
| `d1-forge` | OK | 9 | 0 | |
| `d1-responder` | OK | 13 | 0 | |
| `shadnet-wire` | OK | 5 | 0 | |
| `shadnet-proto` | Failed without protoc; OK with venv protoc | 0 | 0 | No tests |
| `shadnet-server` | OK with venv protoc | 69 | 2 | Both failures are the proto sha256 control. Cause is this clone's `core.autocrlf=true` checkout (CRLF); `git show HEAD:d1-server/proto/shadnet.proto \| sha256sum` equals the recorded `61f4fef4...` |
| `d1-oracle` | OK with venv libclang/cmake/ninja | 42 | 13 | All 13 need the eboot ("Eboot(... cannot find the path specified)"); `sensor::every_sensor_control_passes` also fails for that reason |
| `d1-activity-host` | OK with venv tools | 58 | 9 | All 9 need the eboot via the schema codec |
| `d1-harness` | **Does not compile on Windows** (21 errors: uinput ioctl, mkfifo, sigaction, unix fs) | - | - | Linux-only |
| `d1-live` | **Does not compile on Windows** (66 errors) | - | - | Linux-only |
| `d1-replay` | Not attempted | - | - | Depends on `d1-live` |
| `d1-scope` | Not attempted | - | - | Depends on `d1-live` and `d1-replay` |

Totals for what ran: 618 passed, 25 failed across the server crates and standalone trees; at least 65 of the passes are vacuous early returns. Every failure traces to a missing private input or the CRLF checkout; I found no failure that indicates a code defect.

### 4.3 `controls` subcommands

| Command | Result |
|---|---|
| `cargo run -p d1-pkg -- controls` | exit 2, "estate readable" FAIL (no dump) |
| `cargo run -p d1 -- controls` | exit 2, 1 of the listed controls failed (C-CRASH-4, needs repo `runs/`) |
| `d1-eboot controls` | fails opening `dumps/patch-01.29-CUSA00219/eboot.bin` |
| `cargo run --bin d1-trace -- controls` | exit 1, needs `runs/` |

### 4.4 Python

There is no Python test suite (no pytest files, no requirements file).

- All 46 tracked `.py` files parse (`ast.parse`).
- `capture-rig/send-receive-ledger.py --self-test`: PASS, exit 0.
- `capture-rig/pkg-metadata.py --controls`: exit 0, prints "ALL CONTROLS PASS" with both controls SKIPPED (packages absent). A green result with zero controls evaluated.
- `capture-rig/session-params.py --self-test`: exit 2, "1 CONTROL(S) FAILED"; I did not isolate which control.
- `capture-rig/probe-guards.py --self-test`: no such flag (my wrong guess; not a repo defect).

### 4.5 Final state of the clone

`git status --short` in d1preservation: **empty**. Ignored build output only: `d1-server/target/`, `d1-observe/target/`, `d1-trace/target/`.

---

## 5. Comparison with D1 Reimagined

Method: `git ls-files -s` blob hashes for d1preservation against `ps4/` in d1reimagined-source (working-tree byte comparison is unreliable here because of CRLF conversion).

- d1preservation: 423 files. D1R `ps4/`: 724 files.
- **341 paths in common; 264 identical blobs, 77 changed.**
- Changed files concentrate in `d1-oracle` (18), `d1-activity-host` (11), `d1-eboot` (7), `d1-bap` (6), `d1-harness` (4), `d1-pkg` (3), `d1` (3), plus `Cargo.toml/lock`, `ATTRIBUTION.md`, `proto/*`, `design/licensing.md`, `status/TODO.md`, four capture-rig scripts and the three root docs.
- Unchanged: all 11 patches, all 4 loadouts, all of `d1-scope`, `d1-replay`, `d1-forge`, `d1-trace`, most of `d1-live`, every design doc except `licensing.md`, and status docs other than TODO.
- **Added downstream:** crates `d1-build`, `d1-mp`, `d1-rsat`; `ps4/fixtures/56578/`; `ps4/profiles/`; and, outside `ps4/`, `scripts/d1_pkg.py` (a separate package reader), `tools/charm_probe`, `tools/script-host`, `missions/`, a large `lab/history`.

**82 paths exist only in d1preservation:**

| Group | Count | Present anywhere in D1R by content? |
|---|---|---|
| `capture-rig/characters`, `profiles`, `unlocks` `.bin` | 17 | No |
| `capture-rig/inventory/*.bin` | 13 | 3 blobs reappear under `ps4/fixtures/56578` or `lab/history` |
| `capture-rig/rosters*/*.bin` | 14 | 9 blobs reappear under `lab/history` |
| `capture-rig/testdata/*` | 6 | No |
| `capture-rig/launch_knowledge.json` | 1 | No |
| `d1-observe/fixtures/*.jsonl`, `docs/*.png` | 6 | No |
| `d1-server/crates/d1-eboot/tests/fixtures/*` | 7 | No |
| `d1-server/crates/d1-scope/tests/fixtures/*` | 9 | No |
| `d1-server/crates/d1-run/testdata/gate-trace-excerpt.bin`, `d1-server/signon.bin` | 2 | No |
| `ghidra/lists/*`, `ghidra/structs/d1-structs.tsv` | 5 | No |
| `CLAUDE.md`, `status/cfw-console.md` | 2 | No |

This matches D1R's rule against "derived binary fixtures" (`AGENTS.md`). Nothing unique to d1preservation is code.

**Attribution downstream:** `CREDITS.md:7-20` credits aknumbers, links the GitLab repo, states GPL-2.0-or-later, and says `ps4/` is "their source, from the `d1preservation-main` snapshot of 11 August 2026". `THIRD_PARTY_NOTICES.md` says the subtree keeps its GPL-2.0-or-later notices and `ps4/d1-server/ATTRIBUTION.md`, and that D1R's root GPL-2.0-only default does not replace them. `COPYRIGHT.md` reserves upstream contributors' copyright.

---

## 6. Component table

Status key: verified-by-test = tests passed here exercising real logic; builds-untested = compiled here, meaningful tests need private inputs; partial; experimental; mock; broken (on this host).

| Component | Path | Language | Status | Build-specific? | In D1 Reimagined? | Reuse | Required work |
|---|---|---|---|---|---|---|---|
| Content package reader | `d1-server/crates/d1-pkg/src/lib.rs` | Rust | partial: 10 real tests pass; estate checks unrun | No in code; validated on 01.29 / version 7 only | Yes, modified (3 files) | B | Verify header layout against 2.6.0.2 packages; add magic/version check; port to C++ or wrap; GPL obligations |
| CDN manifest generator | `d1-server/crates/d1-pkg/src/manifest.rs` | Rust | builds-untested | Schema from 01.29 client | Yes | D | Server-side only |
| Package format documentation | `design/content-and-packages.md` sections 1-3 | Markdown | reference (unverified here) | 01.29 addresses; layout facts may carry over | Yes, identical | C | Re-verify each field on your data |
| Oodle decode via eboot | `d1-oracle/src/oodle.rs`, `capture-rig/oodle/` | Rust, Python | builds-untested | Yes: 3 fixed addresses + memset return site | Yes, modified | D | A native port needs a real decoder; this approach requires executing the PS4 eboot |
| Native codec oracle | `d1-server/crates/d1-oracle` | Rust + Unicorn | builds-untested (42 pass, 13 need eboot) | Yes | Yes, 18 files changed | C | Re-derive every address for another build |
| Eboot static analysis | `d1-server/crates/d1-eboot` | Rust | builds-untested (47 of 57 tests vacuous) | Yes: sha256 and length pinned | Yes, 7 changed | C | Generic ELF/RTTI parts reusable for analysis after unpinning |
| BAP wire protocol | `d1-server/crates/d1-bap` | Rust | verified-by-test (161 pass; 10 eboot-derived checks skipped) | Constants derived from 01.29 | Yes, 6 changed | C (D for a serverless native port) | Only relevant if the native runtime speaks the original protocol |
| Activity Host service | `d1-server/crates/d1-activity-host` | Rust | partial: 58 pass, 9 need eboot | Yes via oracle codec | Yes, 11 changed | C | World-state semantics reference only |
| Responder (HTTP/TLS/BAP) | `d1-server/crates/d1-responder` | Rust | verified-by-test (13 pass); not run as a service | Build string hardcoded | Yes, 2 changed | D | None for native port |
| shadNet server stack | `shadnet-wire`, `shadnet-proto`, `shadnet-server` | Rust | verified-by-test (74 pass; 2 CRLF-artifact failures) | No (emulator protocol) | Yes | D | Emulator-specific |
| Run ledger and CLI | `d1-run`, `d1` | Rust | verified-by-test (27 pass, 1 needs `runs/`) | Partly (crash symbolizer) | Yes | D | None |
| Loadout model | `d1-loadout`, `loadouts/*.json` | Rust, JSON | verified-by-test (25 pass) | No (Bungie API hashes) | Yes | B | Item-hash data model could inform inventory design; needs Bungie manifest |
| Loadout editor | `d1-forge` | Rust + egui | verified-by-test (9 pass); GUI not launched | No | Yes, identical | D | None |
| Live memory tools | `d1-live`, `d1-scope`, `d1-replay` | Rust | broken on Windows (Linux ptrace) | Yes | Yes, mostly identical | D | Linux + shadPS4 only |
| Harness / virtual pad | `d1-harness` | Rust | broken on Windows (uinput) | No | Yes, 4 changed | D | Linux only |
| Trace viewer | `d1-trace` | Rust + egui | verified-by-test (123 pass); `controls` needs `runs/` | Probe decode pinned | Yes, identical | D | None |
| Conversation debugger | `d1-observe` | Rust + egui | verified-by-test (11 pass) | No | Source yes; fixtures no | D | None |
| Capture rig scripts | `capture-rig/*.py`, `*.sh` | Python, Bash | experimental; 46 files parse, 1 self-test pass, 1 fail | Mostly yes | Yes (65 files) | D | Linux rig only |
| CFW dump runbook | `capture-rig/CFW-DUMP-RUNBOOK.md` | Markdown | reference | Firmware 10.01 | Yes | C | Describes obtaining decrypted data from an owned console |
| PS4 app-PKG metadata reader | `capture-rig/pkg-metadata.py` | Python | builds-untested (controls skip) | No | Yes | C | Reads `param.sfo` of Sony PKGs; could confirm APP_VER of your data |
| shadPS4 patches | `patches/*.xml` | XML | experimental | Yes: 01.29 addresses | Yes, identical | D | Includes a signature-check bypass for the lab manifest |
| Ghidra scripts | `ghidra/` | Java, Bash | untested | Lists/structs yes; scripts generic | Scripts yes; lists/structs no | C | Usable as a Ghidra seeding pattern for another eboot |
| Synthetic object fixtures | `capture-rig/{characters,profiles,inventory,rosters*,unlocks}` | binary | mock | Encoded by 01.29 codec | Mostly no | C | Wire-encoded; not a native data model |
| Test JSON fixtures | `capture-rig/testdata`, `d1-observe/fixtures` | JSON | mock | No | No | D | None |
| Design docs (protocol, state machines) | `design/*.md` | Markdown | reference | Addresses yes; concepts no | Yes, identical bar one | C | `architecture.md` block table is a useful engine-subsystem map |
| Status docs | `status/*.md` | Markdown | reference | - | Yes bar `cfw-console.md` | C | Historical |

---

## 7. Licence situation

- **No top-level LICENSE or COPYING file.**
- `d1-server/LICENSE`: GPL version 2 text (339 lines).
- `d1-server/Cargo.toml:25` sets `license = "GPL-2.0-or-later"`; all 16 member crates inherit it (`license.workspace = true`). `d1-scope`, `d1-observe`, `d1-trace` each declare `GPL-2.0-or-later` directly. So every Cargo manifest has a licence field.
- SPDX `GPL-2.0-or-later` headers are present on most source files, including capture-rig Python. 25 code files lack one: 6 in `d1-bap/src`, all 6 in `ghidra/` (5 Java + driver), 13 capture-rig scripts including `run-boot.sh` and `d1-oodle-harness.py`.
- `README.md:33-34`: "Server code is GPL-2.0-or-later". `CONTRIBUTING.md:42`: contributions accepted under GPL-2.0-or-later, "the license of `d1-server/`".
- `d1-server/ATTRIBUTION.md` (closing section) says the server, harness, run tooling "and the research documents" are "offered under GPL-2.0-or-later".
- **But** `design/licensing.md:13-16` says the decision covers `d1-server/` only, that docs and research text "are a separate matter", and "Do not add a repo-root LICENSE implying otherwise". Only 3 of 49 Markdown files carry an SPDX header.
- **Plain reading:** code under `d1-server/`, `d1-observe/`, `d1-trace/` and SPDX-headered files has a clear GPL-2.0-or-later grant. For the design/status docs, the headerless ghidra and capture-rig files, `patches/`, `loadouts/` and the binary fixtures, the repo contains two statements that conflict, and no file-level grant. Treat those as not clearly licensed until the author clarifies. This is not legal advice.
- Third-party content: `proto/shadnet.proto` and `proto/shadps4-client-constants.h` are verbatim from shadPS4 (GPL-2.0-or-later), recorded with hashes and commits in `ATTRIBUTION.md` and `proto/PROVENANCE.md`.
- Consequence for your project: linking or porting `d1-pkg` code makes the result GPL-2.0-or-later. Reimplementing from the documented facts is a separate question the repo itself flags as a judgment call (`design/licensing.md:98-102`).

---

## 8. Surprises

- The upstream snapshot is dated 2026-08-11 and D1R froze it the same day; there has been no upstream movement since.
- Tests are designed to pass when private inputs are missing. A green `cargo test` on a clean clone says little: 47 of 57 `d1-eboot` tests and 8 of 18 `d1-pkg` tests do nothing.
- `pkg-metadata.py --controls` prints "ALL CONTROLS PASS" with every control skipped.
- The project forbids reading unlicensed or AGPL prior art, including Tiger-engine community tools; its package knowledge is independently derived from the eboot's `register_package` disassembly. D1R relaxed this downstream and uses tiger-pkg, Charm and Blam Network's tools.
- The repo itself documents that guest-side probe traces cannot be reproduced from it (private shadPS4 patches).
- `patches/CUSA00219-lab-manifest*.xml` disable the client's manifest RSA check by a one-byte data patch; the docs flag everything downstream as `synthetic_ancestor`.
- `BOOTSTRAP.md` names three Rust trees; there is a fourth (`d1-server/crates/d1-scope`, its own workspace) that the build step does not mention.
