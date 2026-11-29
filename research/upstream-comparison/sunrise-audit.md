# Sunrise audit (docs site + repo) for Destiny 1 PS4 package work

Date of audit: 2026-11-29. Read-only. Nothing was built, run or downloaded beyond the public HTML pages.

Sources
- A. `projectsunrise.dev` docs. Fetched successfully (HTTP 200) and read in full as text:
  `destiny-1/the-build`, `platform-layer`, `rendering`, `time-and-frame-pacing`, `compared-with-pc`,
  `activity-host`, `actors-and-ai`; `mission-scripting/` and `sunrise/` (overview pages only);
  `/imprint/`. The Destiny 1 section has exactly those seven pages in its navigation; there is no
  D1 "Packages", "Audio", "Tags" or "Strings" page. For contrast I also read `destiny-2/packages`
  and skimmed `destiny-2/the-build`, `destiny-2/audio-and-music`, `destiny-2/tags-and-definitions`.
  No page failed.
- B. `C:\Platinum Banner\third_party\sunrise` at commit `f5a4c67` (2026-11-16).

Legend: **[S]** = stated by the source. **[I]** = my inference. **[U]** = the source itself marks it
unverified/assumed/not checked.

Build provenance of the D1 pages **[S]**: every D1 fact is about the **PS4 executable v1.29**
(CUSA00219 US, September 2016, module `tiger_release_final`, 29.1 MB, Sony clang, unobfuscated, full
RTTI). The **Xbox One build 56578** (12 April 2017, MSVC, XDK Nov 2015) is used only as a
cross-check. Package statistics (1,647 files etc.) are from the author's PS4 1.29 install.

**Mismatch to keep in mind [I]:** our corpus is PS4 content build 56578 / app 01.33 with 2,105
`.pkg` files. That is a later PS4 patch than 1.29 (the number 56578 equals the Xbox cross-check
build). Layouts probably hold; every *count* on the site (1,647 packages, 57,741 textures, 159,964
`.wem`, "three mode-0 packages") should be expected to differ and must not be used as a pass/fail
oracle.

---

## 1. Package / entry level

All from `destiny-1/the-build`, section "Packages" **[S]**, PS4 1.29.

Header fields given (the page does not give the total header size; file size at +0x13C is consistent
with our 0x140 header):

| offset | field |
|---|---|
| +0x00 | u16, value 24 (format version) |
| +0x04 | u16 package id |
| +0x06 | u16 block mode; 0 = "each entry is one plain read" |
| +0x20 | u16 patch number |
| +0x22 | u16 language: 0 none, 1 English, 2..7 others |
| +0xB4 / +0xB8 / +0xBC | entry count / entry table offset / its SHA-1 |
| +0xD0 / +0xD4 / +0xD8 | block count / block table offset / its SHA-1 |
| +0xEC / +0xF0 / +0xF4 | symbol count / offset / SHA-1; rows are 68 bytes |
| +0x13C | file size |

Entry record, 16 bytes **[S]**:

| offset | size | field |
|---|---|---|
| +0x00 | u32 | `tag`: "data tag, schema class id, or 0xFFFFFFFF for most GPU data" |
| +0x04 | u16 | `flags` (selects load handler) |
| +0x06 | u8 | `heap` |
| +0x07 | u8 | `type` |
| +0x08 | u64 | `location`: bits 0-13 block index; bits 14-27 offset in block in 16-byte units; bits 28-57 size |

Note the D1 split of the second dword: it is **u16 flags + u8 heap + u8 type**, not one 32-bit word.

Entry flags -> load handler, tested **in this order** **[S]**:

| mask | handler |
|---|---|
| 0x4 | high mip (streamed top mip data) |
| 0x300 | movie |
| 0x100 | Havok |
| 0x200 | sound |
| 0x90 | schema (tag/definition data) |
| 0x1 | GPU data |
| 0x60 | GPU header |

That is the complete statement; the page gives no further bit table. **[I]** The order implies
0x300 is tested as "both bits set" before the single-bit 0x100 / 0x200 cases. Whether 0x90 and 0x60
are "all bits" or "any bit" tests is not stated. Meaning of `heap` values is not stated (Rendering
says resource callback slot 15 picks a "heap choice from flag bit 1" **[S]**, and the platform page
lists heaps 0..4 with heap 2 GPU-visible **[S]**; linking the entry `heap` byte to those heap numbers
is **[I]**).

`type` byte **[S]** (from `destiny-1/rendering`, "What loading does per type"; "the resource system
calls each slot with the tag's type byte"; ids identical on PS4 and Xbox):

| type | kind |
|---|---|
| 1-3 | texture |
| 4 | vertex buffer |
| 6 | index buffer |
| 7 | constant buffer |
| 8 | pixel shader |
| 9 | vertex shader |
| 10 | geometry shader |
| 11, 14 | **[U]** assumed LS / ES stages |
| 12, 13 | **[U]** assumed HS / CS stages |
| 16 | sampler |
| 18 | unknown (a handler exists) |

Types for non-GPU entries (movie, Havok, sound, schema) are **not documented**. So resource kind is
determined by: flags (handler family) -> for GPU families the `type` byte -> for schema entries the
class id in `tag`. **[I]** A GPU *header* entry (0x60) and a GPU *data* entry (0x1) are separate
entries; the docs do not say how a header is linked to its data entry.

Tag/handle encoding **[S]**: `tag = 0x80000000 | (package_id + 0x400) << 13 | entry_index`.
**[I]** That is arithmetically the same as the D2 form `0x80800000 + (package_id << 13) + index`
used in the repo. Handle -> pool decode **[S]** (Rendering, "Handles"): `s = (int32)h >> 13;
pool = s & ((s >> 18) | 0x3FF); index = h & 0x1FFF`; pool entry 64 bytes (base +0x10, stride +0x30,
mask +0x34).

Block record, 32 bytes **[S]**: u32 file_offset; u32 stored_size; u16 patch (the patch file that
holds the bytes); u16 flags (bit 0 = Oodle-compressed; no other bits documented for D1); 20-byte
SHA-1 "of the stored bytes" (i.e. of the compressed bytes). A block decodes to at most 0x40000
bytes; an entry may run on into following blocks.

Block mode **[S]**: only three "shared manifest packages" use block mode 0; their blocks are stored
plain and back to back, so a plain file read equals a block read. Other mode values are not
enumerated.

Not documented / open **[S: listed under "Not checked"]**: the contents of the 68-byte symbol-table
rows.

D2 PC contrast (build 86657, format version 38, `destiny-2/packages`) - do not apply to D1: 0x180
header, RSA signature at 0x800, 48-byte block records with AES-GCM tag and flags 0x2/0x4 for
encryption, entry dword +4 read as "file type bits 9-15, subtype bits 6-8" (itself marked **[U]**),
typed-array prefixes with marker `0x80809FBD`. None of that is claimed for D1; D1 PS4 is stated to
be unencrypted at executable level and no block encryption flag is mentioned.

## 2. Content formats

What the D1 pages actually say is thin; most format internals are absent.

- **Textures [S]** (PS4 1.29): no load-time conversion. Package holds a complete GCN (Gnm) texture
  descriptor plus pre-tiled GCN pixel data. PS4 texture header is **0x54 bytes**: +0x00 32-byte GCN
  texture descriptor; +0x28/+0x2A/+0x2C u16 width/height/depth; +0x31 mip count; +0x34 has streamed
  mips; +0x35 block-compressed; +0x40 dimension. Entry types 1-3. Low mip chain = half
  width/height (min 1) and one mip fewer; block-compressed low chain rounds up to multiples of 4.
  High mips are separate entries (flag 0x4). GPU descriptor keeps a 40-bit address (texture) / 44-bit
  (buffer). No magic value: textures are identified by entry flags + type only. Format enum values
  are not listed (only run-time texture kinds 0/1/2 -> engine formats 72/83/71, and 13 surface
  formats with 7 and 8 = depth). Xbox packages instead hold a DXGI format + Durango tile mode.
  **[I]** A native reader must de-tile (GpuAddress-style) using the tile mode inside the 32-byte
  descriptor; the page gives no descriptor bit layout.
- **Shader headers [S]**: 37,451 shader headers, 26,402 distinct programs. A shader is a Gnmx
  vertex/pixel shader struct pointing at GCN machine code; header dword bits 0-22 = size, bit 23 =
  "uses shader resource table". Engine VS object wraps it at +0x14 with fetch-shader GPU address at
  +0x08; PS program address at +0x08/+0x0C; VS at +0x1C/+0x20. Package shaders ship with a prebuilt
  fetch shader. 29 built-in shader blocks in the executable carry the tag `OrbShdr` (that string is
  in the exe; whether package shader data also carries `OrbShdr` is not stated; **[I]** Gnm shader
  binaries normally do).
- **Vertex / index / constant buffers [S]**: types 4/6/7; VB object address +0x28, count +0x30; IB
  address +0x30, 32-bit flag +0x38, count +0x3C. Index type 0 = 16-bit, 1 = 32-bit. Input layout =
  element count, per-stream stride, then 8-byte elements (format, byte offset, stream). No vertex
  format enum given.
- **Movies [S]**: CRI USM (CRI Movie 3.50 / Sofdec2): CRI MPV 2.100 video with ADX and HCA audio,
  software-decoded. 16 movies, all USM, 4,413 MiB. Entry flags 0x300. Bink is dead code. No magic is
  quoted. **[I]** USM files start with ASCII `CRID` chunks; movie entries should be uncompressed or
  at least recognisable once located by flags.
- **Sounds [S]**: Wwise. "The newest package files hold 159,964 `.wem` sounds, all Vorbis, and
  48,399 soundbanks with no sound inside." No ATRAC9 content despite the decoder being set up. Entry
  flags 0x200. No header layout or magic quoted for D1. (D2 page: bank version 113, package type 26
  subtype 5 - D2 only.) **[I]** `.wem` = `RIFF`...`WAVE` with Wwise Vorbis format tag 0xFFFF;
  soundbanks start `BKHD`.
- **Havok [S]**: Havok 2012.2.0; entry flag 0x100. Nothing on layout.
- **Schema/tag data [S]**: flag 0x90; `tag` field holds a schema class id; Xbox `.schmr` section has
  the schema table and 5,871 schema ids match PS4. One class id is quoted on a D1 page: squad value
  schema `0x8080071E` (0x7C bytes).
- **Strings / localisation**: only the header language field (+0x22). Nothing else for D1.
- **Models/meshes, skeletons/animation, maps/world layout**: **nothing** format-level for D1. The
  actors page describes the animation system from Bungie's SIGGRAPH 2014 course, explicitly not
  checked against D1 code or packages **[U]**.

## 3. Oodle

- D1 pages **[S]**: Oodle is linked statically into the PS4 exe (78 system calls in its own
  platform code, which runs only at boot); block flag bit 0 marks an Oodle block; decoded size at
  most 0x40000; the hash is checked first, then a decode job runs and "Oodle copies out of" the 256
  KiB read buffer. **No Oodle version, codec name, function name, or out-of-game decode method is
  given for Destiny 1.**
- D2 page + repo **[S]**, D2 PC 86657 only: decoder is the game's own `oo2core_3_win64.dll`, export
  `OodleLZ_Decompress`; real decoded size is not recorded, and that DLL only accepts output sizes
  that are multiples of 0x4000, so Sunrise steps down from 0x40000 by 0x4000 until a call succeeds
  (`Sunrise/src/middleware/compression/oodle/oodle_installed.cpp`, `oodle_runtime.cpp`). The repo
  mentions Kraken (codec value 8) only for *compressing* its own server objects, not as a statement
  about package blocks.
- **[I]** Whether D1 PS4 blocks carry the same "decoded size not recorded / 0x4000 step" property
  is unknown from these sources. Sunrise contains no Oodle implementation, only a wrapper around
  the proprietary DLL shipped with D2. It offers nothing reusable for a clean decoder.

## 4. Engine structure useful for a native reader/renderer (PS4 1.29 unless noted)

- **File I/O path [S]**: one thread `FILE ASYNC IO` over Fios2 does all package reads; mount roots
  `/app0/`, `/download0/`, `/temp0`. Request = 32-bit offset; 32-byte descriptor (offset, length,
  buffer, file id, request index). Xbox uses `CreateFileA`/`ReadFileEx`.
- **Block hash check [S]**: a block is read in one request, length rounded up to 2,048 bytes. If
  bit 0 of the runtime block record's byte +114 is set, SHA-1 is computed on two jobs and compared;
  mismatch halts with "hash verification failed for package". Ring of 4 runtime block records, 176
  bytes each, each with a fixed 256 KiB buffer; states 1 issue, 2 reading, 3 hash+decode, 4 done, 5
  requests completed; failed reads retried up to 4 times; decode skipped after mismatch.
- **Memory [S]**: 5 heaps + "Tag Memory" (256 MiB reserved, holds the package index). Heap 2 is
  GPU-visible, write-combined, ~2.46 GiB committed.
- **Resource system [S]**: 15-slot backend callback table called per package tag with (type byte,
  handle, GPU data address): 1 header size per type, 2 create, 3 destroy, 4 move fix-up, 5/6/7
  run-time and composite (gear) textures, 11 re-point mips for streaming, 12 all mips resident, 15
  heap choice. PS4 "load" only patches addresses into descriptors already in the package.
- **Render pipeline [S]**: Bungie render API over statically linked libGnm/libGnmx; no virtual
  interface. 7 contexts (1 primary + 6 deferred), 64-record ring submitted in ring order, 0x938-byte
  records, GPU frame-label wait polling every 300 us. 96 surfaces (224 bytes) + 256 slot surfaces,
  20 fixed surfaces / 20 recipes, 13 surface formats. Topology enum 0..15 (3 = tri list, 5 = strip,
  6 rect list, 7 quad list). 7 shader stages. Material bytecode binds textures (opcode 0x46) and
  samplers (0x47); interpreter otherwise undocumented **[U]**. Blend/depth/raster come from preset
  tables of 132-byte rows. One orbit frame = 5,720 API calls, 282 draws.
- **Frame pacing [S]** (same engine in D1 PS4/Xbox, D2): fixed 30 ticks/s, one tick per frame;
  frame interval 33,366 us, queued-tick step 33,333 us; gameplay time counted in ticks; pump thread
  `TIME_CONTROL` sleeps on a semaphore then spins, clock = TSC; fixed-clock byte = 1 so slow frames
  slow the game. Per-frame (not per-tick) systems: auto-exposure, UI millisecond clock (truncates
  fractions), hold-frame counters. Useful if a reimplementation runs above 30 fps.

## 5. Scripting / activity host / actors (one paragraph each)

- **Mission scripting**: this section documents Sunrise's own Lua SDK for **Destiny 2** (scripts
  under `Sunrise/scripts/<name>/<name>.lua`, libraries `lib.flow`, `lib.mission_lib`, etc.) run by
  its local server to react to client events and send spawn/door/objective requests. It is not a
  description of Bungie's script format and has no D1 content, opcodes or binary layouts.
- **Activity host (D1)**: summarises Bungie's GDC 2015 talk (light host process runs the mission
  script; clients report Sense data and receive Auth data; simulation and physics stay on consoles)
  and confirms from the PS4 client a 49-entry activity message enum (ids 19-42 for entity-index
  leases, authority masks, `script_state`, `script_event`), the join order, a 640-slot authority
  mask mirror, and squad state schema `0x8080071E`. Bit layouts are unchecked.
- **Actors and AI (D1)**: mostly a recap of the SIGGRAPH 2014 animation course (75 action types,
  N x N interrupt table, control-based rig, layered animation), explicitly not checked against D1
  data; verified parts are a 64-byte faction allegiance table, a 1,500-byte faction lookup table,
  and 21 object-filter types matching D2.

## 6. Licence and reuse

- **Repo**: GPL-3.0 (`LICENSE`). Vendored Detours (MIT), Dear ImGui (MIT), Lua 5.4.8 (MIT), SQLite
  (public domain). Copying code into our reader would make the result GPL-3.0. There is nothing in
  it worth copying for D1 anyway (below). Reading it for facts is fine.
- **Website text**: no licence is stated anywhere on the pages or the imprint (imprint: owner
  Stanislaus Dusek, Vienna; credits; "not affiliated with Bungie or Sony"). **[I]** Default
  copyright applies: use the facts (offsets, enums, counts), cite the page, do not copy prose or
  tables wholesale. The README notes AI was used for RE and documentation with human review; treat
  claims as leads to verify, not ground truth.
- **Repo scope [S/I]**: README calls it a "Destiny 2 Offline Preservation Mod". It is a DLL injected
  into D2 PC build 86657: local server emulation, hooks, Lua mission SDK, package reader for D2
  format v38 (`Sunrise/src/middleware/content/packages/reader/`, 48-byte blocks, AES-GCM, typed-array
  prefixes). A search of `Sunrise/src` (2,899 files) for Destiny 1 / PS4 / D1 terms finds **no
  Destiny 1 code**: no D1 header parser, no D1 entry-flag handling, no GCN texture de-tiling, no
  Wwise/USM decoding, no Oodle implementation. D1 knowledge lives only on the website.
- **`Sunrise/resources/bootflow/*.dds`** (18 files, 72 KiB to 10.3 MiB): standard `DDS ` headers,
  uncompressed 32-bit BGRA (e.g. 1920 x 1200), named by D2 tag hash (`0x80A145FF` = package 0x10A,
  entry 0x5FF). `resource.h` describes them as "user-authored bootflow DDS files" embedded as RCDATA
  and swapped in at run time by `client/hooks/bootflow/bootflow_texture_override.*` to replace the
  stock boot-screen textures; README credits an artist and forbids shipping game data. So they are
  presented as the project's own replacement art, **not** extracted game textures. I did not view
  the images, so that is the repo's claim, not independently verified. They are D2-related and
  irrelevant to D1 formats either way.
- **`tools/`**: one script, `generate_faction_turn_ins.py`, which builds D2 faction XP SQL from
  public Bungie manifest JSON tables for build 86657. Nothing package-related.

## 7. Checkable claims (no decompression needed)

Header / table level
1. u16 at +0x00 is 24 in every package.
2. u16 at +0x04 equals the package id in the file name; +0x20 equals the patch number in the name.
3. u16 at +0x22 language is 0..7 and non-zero only on locale packages.
4. +0x13C equals the on-disk file size.
5. SHA-1 of the entry table == bytes at +0xBC; SHA-1 of the block table == +0xD8; SHA-1 of the
   symbol table (count +0xEC, offset +0xF0, 68-byte rows) == +0xF4.
6. Block mode (+0x06) histogram: site says exactly 3 packages (shared manifest packages) are mode 0
   on 1.29. Check count and which values other than 0 occur.
7. In mode-0 packages no block has flag bit 0, and blocks are contiguous
   (`offset[i] + stored_size[i] == offset[i+1]`).
8. Block flags: is any bit other than bit 0 ever set? (Site documents only bit 0 for D1.)
9. Every block's SHA-1 matches the *stored* bytes read from the patch file named by the block's
   `patch` field (including blocks living in older patch files).
10. Uncompressed blocks have stored_size <= 0x40000; and every non-final block of a multi-block
    uncompressed entry is exactly 0x40000.

Entry level
11. Entry byte layout: u16 flags at +4, u8 heap at +6, u8 type at +7. Histogram each separately.
12. Flags only ever use bits from {0x1, 0x4, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200}; record any
    other bit. Tabulate distinct flag values to settle whether 0x90 and 0x60 occur as whole masks
    or as single bits 0x10/0x80 and 0x20/0x40.
13. `tag == 0xFFFFFFFF` should correlate with GPU-data entries (flags & 0x1) ("most GPU data").
14. Entries with (flags & 0x300) == 0x300: site count 16 on 1.29. If stored in uncompressed blocks,
    first bytes should be `CRID` (my expectation of USM, not a site statement). Sum of sizes ~4,413
    MiB on 1.29.
15. Entries with flags 0x200 (and not 0x100): count vs. 159,964 `.wem` + 48,399 soundbanks (1.29,
    "newest package files" only). If any lie in uncompressed blocks: `RIFF`/`WAVE` and `BKHD` magic
    (my expectation).
16. Entries with flags 0x100 only: Havok; uncompressed samples should show a Havok packfile
    signature (expectation, not stated).
17. `type` byte for GPU entries is within {1,2,3,4,6,7,8,9,10,11,12,13,14,16,18}; types 5, 15, 17
    should be absent or rare. Count of types 1-3 headers vs. 57,741 textures (1.29); count of shader
    header types 8-14 vs. 37,451.
18. GPU header entries of type 1-3 have size 0x54 (header size per type is a fixed table).
19. Schema entries (flags 0x90): `tag` is a class id of the form 0x8080xxxx, or a data tag of the
    form `0x80000000 | (pkg+0x400)<<13 | idx` pointing at a valid entry. Class `0x8080071E` should
    exist with entry size 0x7C.
20. Any tag found inside uncompressed schema data decodes to an existing (package id, entry index)
    with index < that package's entry count.
21. Location packing: block index < block count; offset*16 < 0x40000; bits 58-63 zero; size fits the
    span of blocks from the start block.
22. `heap` byte takes a small set of values (site lists heaps 0-4); check whether GPU data entries
    cluster on one value (expected 2 = GPU-visible, inference).
23. Cross-patch rule from D2 (hypothesis for D1): every block of one entry names the same `patch`.

Uncompressed-texture spot check (27% of blocks are plain)
24. For a type 1-3 header entry in a plain block: u16 width/height at +0x28/+0x2A are plausible
    powers of two or UI sizes, mip count at +0x31 <= 13, +0x34 and +0x35 are 0/1, and +0x34 == 1
    coincides with the existence of a matching high-mip entry (flag 0x4).
