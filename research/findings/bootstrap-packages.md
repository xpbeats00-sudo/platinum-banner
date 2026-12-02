# Bootstrap packages — investigation

Date: 2026-11-29. Machine-readable evidence: `bootstrap-packages.json` (same
folder). Reproduce with:

```
python -I tools/locate_in_split_tar.py . bootstrap
python -I tools/inspect_bootstrap.py . gamedata/packages --json research/findings/bootstrap-packages.json
```

Both tools open the archive parts and packages read-only. The original
`packages.tar.0NN` files were not modified.

## Conclusion

**None of these files is, contains, or references the application executable.**
All eleven are ordinary Tiger content packages, the same container format as
the other 2,094 files. "Bootstrap" names the engine's first-loaded *content*
(shaders, a few textures, sounds, a small startup map), not program code. No
EBOOT exists anywhere in the supplied archive.

## 1. Location in the TAR archive

The five requested families resolve to 11 files. Offsets are byte positions in
the logical (concatenated) tar; every tar header checksum on the way was
verified (2,105 members walked).

| File | Size (bytes) | Data offset in logical tar | Part |
|---|---:|---:|---|
| `ps4_bootstrap_01a3_0.pkg` | 18,432 | 4,442,877,952 | `.001` |
| `ps4_bootstrap_01a3_1.pkg` | 14,336 | 4,442,896,896 | `.001` |
| `ps4_bootstrap_01a3_2.pkg` | 14,336 | 4,442,911,744 | `.001` |
| `ps4_client_bootstrap_patchabl_0172_0.pkg` | 18,964,480 | 8,255,059,968 | `.002` |
| `ps4_client_bootstrap_patchabl_0172_1.pkg` | 12,472,320 | 8,274,024,960 | `.002` |
| `ps4_client_bootstrap_patchabl_0172_2.pkg` | 17,139,712 | 8,286,497,792 | `.002` |
| `ps4_client_bootstrap_patchabl_0172_4.pkg` | 43,008 | 8,303,638,016 | `.002` |
| `ps4_client_bootstrap_patchabl_0172_5.pkg` | 38,883,328 | 8,303,681,536 | `.002` |
| `ps4_client_bootstrap_unp3_0.pkg` | 45,121,536 | 8,342,565,376 | `.002` |
| `ps4_client_bootstrap_unp4_0.pkg` | 46,776,320 | 8,387,687,424 | `.002` |
| `ps4_client_bootstrap_unpatchable_0.pkg` | 18,966,528 | 8,434,464,256 | `.002` |

There is no `_3` generation of `0172` in the archive (0, 1, 2, 4, 5 only).

## 2. Hashes, format and metadata

SHA-256 was computed twice per file — from the bytes inside the tar parts and
from the extracted copy — and matched in all 11 cases.

| File | SHA-256 | Id | Gen | Content build | Entries | Blocks (compressed) |
|---|---|---|---:|---:|---:|---|
| `ps4_bootstrap_01a3_0` | `498e5474599f548e049610372454e34b4f2b9cf721a7f1e81296b3784da6faf2` | 0x01a3 | 0 | 41345 | 137 | 1 (1) |
| `ps4_bootstrap_01a3_1` | `058c898a571137086b7d3afedaf46241df1433a1be3ffa72f38d8466178a27b3` | 0x01a3 | 1 | 46419 | 139 | 2 (2) |
| `ps4_bootstrap_01a3_2` | `37b64e9632b43ac45fef4dd5d3e84298b3d905a8fe1d06e273790461a4934b02` | 0x01a3 | 2 | 51854 | 139 | 3 (3) |
| `ps4_client_bootstrap_patchabl_0172_0` | `40f99482d8a7e65cf65b904fa2f96bb15420daec35b42235037129f7dca8951c` | 0x0172 | 0 | 41345 | 1,050 | 78 (7) |
| `ps4_client_bootstrap_patchabl_0172_1` | `489d43d85eff74fb76aa4453f4939c2752ad26e8abc0021ac3d5bc7cfb92bb67` | 0x0172 | 1 | 46419 | 1,056 | 120 (8) |
| `ps4_client_bootstrap_patchabl_0172_2` | `e5c2a393fe4440202849b090cfe18f4377e28c72fd1cbb9a2c483a4ab343d3db` | 0x0172 | 2 | 51854 | 1,062 | 185 (9) |
| `ps4_client_bootstrap_patchabl_0172_4` | `bf50a0b21dbd1f989534a3b84a5d88912ffb63636ee8d7e075b8046dc42b7793` | 0x0172 | 4 | 53559 | 1,062 | 186 (10) |
| `ps4_client_bootstrap_patchabl_0172_5` | `73b604e7119cde264b6b181274a8afe8cd50d00dbd0ad6a1544fe0c5b1ed2999` | 0x0172 | 5 | 55707 | 1,063 | 196 (11) |
| `ps4_client_bootstrap_unp3_0` | `bf7f62c8d6d44992e800fde895200384c111abfd8dfd168debcd293486d187ba` | 0x0179 | 0 | 52553 | 1,063 | 178 (7) |
| `ps4_client_bootstrap_unp4_0` | `35f2c33bbcf8f0fc1699f169b2641b0cbbe6a778a2e05d659c8ae7af7226faee` | 0x0179 | 0 | 55707 | 1,064 | 184 (7) |
| `ps4_client_bootstrap_unpatchable_0` | `3c122c1dc4ff4e7183dd1cb8103ce78dbbb6af638304af30ed0f58bab7f6fa0b` | 0x0179 | 0 | 41345 | 1,051 | 78 (7) |

For all 11: container magic `0x0018`, format version 7, language 0 (neutral),
size field equals file size, entry/block/symbol table SHA-1s all match, no
block flag other than 0 or 1.

## 3. What they contain

Named tags (the symbol table, stored in the clear):

| Family | Named tags |
|---|---|
| `bootstrap_01a3` | `ambient_bootstrap`, `ambient_bootstrap:scenario_client`, `map:bootstrap:root`, `map:bootstrap:9afb727f:root` |
| `client_bootstrap_patchabl_0172` | `client_bootstrap_patchable` (tag `80ae4000`) |
| `client_bootstrap_unp3` / `unp4` / `unpatchable` | `client_bootstrap_unpatchable` (tag `80af2000`) |

Entry classes (type:subtype, labels per `research/upstream-comparison/lizardpeter-audit.md`):

* **`bootstrap_01a3`** — a tiny startup map/scenario: 108 structured tags, 6-8
  global tags, a few shaders, two vertex buffers, one index buffer, one
  texture. About 70 KB of logical data, all compressed.
* **`client_bootstrap_*`** — the engine's baseline GPU and audio content: about
  354 structured tags, 250 pixel shaders and 78 vertex shaders (header + data
  pairs), 18-29 Wwise audio streams, 7-8 Wwise banks plus the Wwise init bank,
  three 3D textures, two 2D textures, four constant buffers. 20-48 MB logical.

Search for executable material: 93-99% of the `client_bootstrap_*` blocks are
stored uncompressed, so nearly all of their content could be searched
directly (18-48 MB per file, every block SHA-1-verified first):

| Marker | Hits in searchable content | Hits anywhere in raw file |
|---|---|---|
| ELF magic `7f 45 4c 46` | 0 | 0 |
| PS4 SELF magic `4f 15 3d 1d` | 0 | 0 |
| PS4 install-PKG magic `7f 43 4e 54` | 0 | 0 |
| `param.sfo` magic / text `param.sfo`, `sce_sys`, `/app0` | 0 | — |
| text `eboot`, `.prx`, `.sprx`, `.elf` | 0 | — |

Limit of this check: the three `bootstrap_01a3` files are fully compressed
(about 70 KB), and 7-11 blocks per `client_bootstrap_*` file are compressed;
those bytes could not be searched as plain text. Their entry classes are the
same content classes as everywhere else, and the files are far too small to
hold a 29 MB executable.

## 4. Inspection with D1 Reimagined's tools

`d1-pkg info` (built from `third_party/d1reimagined-source` at `834bbbb`) was
run on `ps4_bootstrap_01a3_2`, `ps4_client_bootstrap_patchabl_0172_5` and
`ps4_client_bootstrap_unp4_0`. It reports the same magic, version, ids,
generations, build strings, entry/block/symbol counts and compressed-block
counts as above, with all table checks and `layout_ok` true. The earlier
estate-wide `d1-pkg verify --blocks` run covered these files too (0 failures).

## 5. Is the executable distributed separately?

**Yes, per upstream's documentation of a complete dump; it is not inside any
package.**

* `design/content-and-packages.md` §1.6 lists everything in upstream's 01.29
  game folder that is not a `.pkg`: `eboot.bin`, `sku_config.txt`,
  `sce_discmap*.plt`, `sce_module/`, `sce_sys/`. The executable is a separate
  file beside the `packages/` folder.
* D1 Reimagined's build registry places the 01.33 files the same way:
  `CUSA00219/eboot.bin` next to `CUSA00219/packages/`.
* The Sunrise documentation states the game ships its media entirely inside
  the packages and describes the executable as its own 29 MB file.

The supplied archive contains only the contents of the `packages/` folder.

## 6. Comparison with upstream's 01.33 / 01.29 documentation

| Point | Upstream | Supplied data |
|---|---|---|
| `client_bootstrap_patchable` owned by id `0x0172`, tag `80ae4000` | documented (01.29: generations 0-2) | **matches**; generations 0, 1, 2, 4, 5 present |
| `client_bootstrap_unpatchable` owned by id `0x0179`; shipped under two file names sharing id and generation 0 | documented (`unp3_0`, `unpatchable_0`) | **matches**, plus a third file `unp4_0` (build 55707) that upstream's 01.29 corpus did not have |
| The executable registers the unpatchable packages itself by name, without a manifest | documented for 01.29: names `client_bootstrap_unp3_0`, `ui_startup_unp3_0`, `ui_bootflow_unp3_0` | cannot be checked without the executable. The presence of `unp4_0` files for all three families suggests the 56578 executable uses the `unp4` names, but that is an inference |
| These are ordinary packages, not a manifest or executable | documented | **matches** |
| Content build of newest bootstrap layer | — | 55707 for `0172_5` and `unp4_0`; no bootstrap file carries 56578 |

## 7. What this means for the search for the executable

The manifest lead is exhausted: every one of its 2,105 entries is a content
package, and the bootstrap entries are content too. The executable has to come
from the rest of the game's install folder (the files beside `packages/`), not
from this archive.
