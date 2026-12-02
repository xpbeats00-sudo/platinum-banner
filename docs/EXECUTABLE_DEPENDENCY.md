# Executable Dependency

Status date: 2026-11-29. **Status of the executable: NOT ACQUIRED.** No file
that is, contains or references the game executable has been supplied or
examined. Nothing in this document should be read as saying otherwise.

## 1. What was examined

| Item | Result | Evidence | Commit |
|---|---|---|---|
| The whole supplied archive, `packages.tar.001`-`.010` (52,701,281,792 bytes) | 2,105 members, every one a `.pkg`; no other file type | tar header walk with checksum verification (`tools/locate_in_split_tar.py`); extraction log | `73b5494`, `b1876ca` |
| All 2,105 packages | Tiger content containers (magic `0x0018`, version 7); size field, layout and all table SHA-1s match in 2,105/2,105; 964,151/964,151 stored blocks pass SHA-1 | `pb_tests --gamedata`; upstream `d1-pkg verify --blocks` | `73b5494` |
| Five bootstrap families, 11 files (ids `0x01a3`, `0x0172`, `0x0179`) | content packages: startup map, shaders, textures, Wwise audio | `research/findings/bootstrap-packages.md` and `.json` | `b1876ca` |
| Upstream repositories: D1 Reimagined `834bbbb`, d1preservation `59ffd07`, shadPS4 fork `73ef311`, Sunrise `f5a4c67`, lizardpeter/destiny-1 `74651d3` | none ships executable bytes; each states this explicitly | `research/upstream-comparison/*.md`, `research/findings/executable-requirements.md` | `4f785cb`, `b1876ca` |

Hashes of the 11 bootstrap files (SHA-256, identical inside the tar and in the
extracted copy):

| File | SHA-256 |
|---|---|
| `ps4_bootstrap_01a3_0.pkg` | `498e5474599f548e049610372454e34b4f2b9cf721a7f1e81296b3784da6faf2` |
| `ps4_bootstrap_01a3_1.pkg` | `058c898a571137086b7d3afedaf46241df1433a1be3ffa72f38d8466178a27b3` |
| `ps4_bootstrap_01a3_2.pkg` | `37b64e9632b43ac45fef4dd5d3e84298b3d905a8fe1d06e273790461a4934b02` |
| `ps4_client_bootstrap_patchabl_0172_0.pkg` | `40f99482d8a7e65cf65b904fa2f96bb15420daec35b42235037129f7dca8951c` |
| `ps4_client_bootstrap_patchabl_0172_1.pkg` | `489d43d85eff74fb76aa4453f4939c2752ad26e8abc0021ac3d5bc7cfb92bb67` |
| `ps4_client_bootstrap_patchabl_0172_2.pkg` | `e5c2a393fe4440202849b090cfe18f4377e28c72fd1cbb9a2c483a4ab343d3db` |
| `ps4_client_bootstrap_patchabl_0172_4.pkg` | `bf50a0b21dbd1f989534a3b84a5d88912ffb63636ee8d7e075b8046dc42b7793` |
| `ps4_client_bootstrap_patchabl_0172_5.pkg` | `73b604e7119cde264b6b181274a8afe8cd50d00dbd0ad6a1544fe0c5b1ed2999` |
| `ps4_client_bootstrap_unp3_0.pkg` | `bf7f62c8d6d44992e800fde895200384c111abfd8dfd168debcd293486d187ba` |
| `ps4_client_bootstrap_unp4_0.pkg` | `35f2c33bbcf8f0fc1699f169b2641b0cbbe6a778a2e05d659c8ae7af7226faee` |
| `ps4_client_bootstrap_unpatchable_0.pkg` | `3c122c1dc4ff4e7183dd1cb8103ce78dbbb6af638304af30ed0f58bab7f6fa0b` |

## 2. What was ruled out

* **The executable is not in the supplied archive.** Zero non-`.pkg` members.
* **The executable is not inside the bootstrap packages.** In the eight
  `client_bootstrap` files 93-99% of content is stored uncompressed and was
  searched after block-hash verification: no ELF, PS4 SELF or PS4 install-PKG
  signature and no `eboot`, `.prx`, `.sprx`, `.elf`, `param.sfo`, `sce_sys` or
  `/app0` text. The remaining compressed blocks and the three fully compressed
  `bootstrap_01a3` files (about 70 KB each) cannot hold a 29 MB image.
* **"Bootstrap" does not mean program code.** Named tags are
  `ambient_bootstrap`, `map:bootstrap:root`, `client_bootstrap_patchable`,
  `client_bootstrap_unpatchable`: first-loaded content.
* **No upstream repository distributes it.** All five say so.

Not ruled out, because it was not checked: whether some *other* package among
the 2,105 embeds executable-like data in compressed blocks. Nothing suggests
it; upstream's layout places the executable as a separate file.

## 3. The expected executable

Sources: D1 Reimagined `ps4/capture-rig/builds.json` and `docs/STATUS.md`;
d1preservation `BOOTSTRAP.md`; Sunrise documentation; measurements on the
supplied packages. "Verified here" means measured on files on this machine.

| Property | Value | Basis |
|---|---|---|
| Platform | PlayStation 4 | upstream; supplied packages are PS4 (`ps4_` names, platform word 7) — verified here |
| Architecture | x86-64, little-endian | PS4 hardware; upstream describes a Sony clang release build. **Not verified here** (no file) |
| Title id | `CUSA00219` | upstream registry. **Not verified here** (no `param.sfo`) |
| Region | US (publisher code `UP0002` per d1preservation) | upstream only |
| Public update number | 2.6.0.2 (your statement) | no upstream file maps this to a build number |
| Package version | `01.33` | upstream, read from its `param.sfo` and `changeinfo`; upstream notes the executable has not reported its own version |
| Build label | `56578.17.04.12.1251.evil` | upstream registry; **content build 56578 verified here** in 29 supplied packages |
| Launch file name | `eboot.bin`, in `CUSA00219/` beside `packages/` and `sce_sys/` | upstream registry layout |
| Launch image | 29,276,248 bytes, SHA-256 `ebee5df27aca00057f223b96edab461917e1a7e837b4017b7d6d84b0ae7a2a02` | upstream registry |
| Analysis image | `eboot.elf`, 29,249,016 bytes, SHA-256 `672f03411c0503dfbcda804cbb9fb27cdd9a8d73a8bcb71bf0c4f688073b0833` | upstream registry |
| Container format of each image | **Unknown** | the registry gives names, sizes and hashes only. The 27,232-byte size difference is consistent with the launch file being a container around the ELF, but that is an inference |
| ELF type, entry point, segment layout | **Unknown** | no file |
| Module name | `tiger_release_final` | Sunrise, for the 1.29 executable; **unknown for 01.33** |
| Companion modules loaded beside it | `libc.prx`, `libSceFios2.prx` | Sunrise, for 1.29; d1preservation lists `sce_module/` in the game folder. **Unknown for 01.33** |
| Console system modules | 26 (firmware 10.01, Linux reference) or 37 (firmware 11.00, Windows readiness check) | upstream; names and hashes are in neither repository |
| Other files in the game folder | `sku_config.txt`, `sce_discmap*.plt`, `sce_module/`, `sce_sys/` | d1preservation, for 01.29 |

Reference build for comparison (not the target): 01.29, build
`52553.16.09.28.1551.evil`, `eboot.bin` 29,148,264 bytes, SHA-256
`7271fcb926401df8defb126cb8eb2b247134138b81e401bbacb2ab60791b7954`.

## 4. What remains unknown

1. Whether you hold, or can lawfully obtain, the files beside `packages/`.
2. The actual format and contents of the 01.33 launch and analysis images.
3. The module list for either firmware.
4. Whether the supplied 2,105-file content set is exactly what the 01.33
   executable expects (upstream's own set is cited as 1,647 tables).
5. Whether the 01.33 executable registers the `unp4` package names (the
   supplied data has `unp4` files; upstream documented `unp3` for 01.29).
6. The 01.33 client's package-descriptor limit (1,392 packages would be
   declared; 1,325 was the limit measured on 01.29).

## 5. What depends on the executable

| Work | Needs executable? |
|---|---|
| Booting the original game through the emulator route | **Yes** (plus system modules and title metadata) |
| Upstream's decompression route (`d1-oracle oodle`) | **Yes** (runs the game's own decoder) |
| Function maps, Ghidra project, address re-derivation | **Yes** |
| Any rehosting or recompilation toward a native port of the original program | **Yes** |
| Container reading, integrity checks, catalogues, uncompressed-entry extraction | No — done |
| Decompression through a user-supplied stock Oodle DLL (lizardpeter's reported route) | No executable, but needs that DLL; not reproduced here |
| Native Windows application, renderer, input, tests | No — see `DEVELOPMENT_ROADMAP.md` |

See `EXECUTABLE_SOURCE_OPTIONS.md` for where the file could come from and
`EXECUTABLE_VALIDATION.md` for how to check one.
