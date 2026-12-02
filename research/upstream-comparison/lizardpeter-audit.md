# lizardpeter/destiny-1 — audit

Date: 2026-11-29. Submodule `third_party/lizardpeter-destiny-1` at `74651d3`.
Read-only review; nothing from it was built or run.

## What it is

A research workspace (about 1,830 files: ~700 Python tools, ~38 Rust files,
evidence JSON, notes, specs, CI workflows) that reverse-engineers **what is
inside** Destiny 1 Tiger packages and exports assets. Its primary corpus is
PS4 final-era packages, the same kind supplied here; Xbox One packages are its
cross-check. It commits no game files, no Oodle binary and no executable bytes.

**Licence: none.** With no licence there is no permission to copy, adapt or
redistribute its code or text. It is used here only as a source of format
facts, each of which is re-verified on the supplied data before being relied
on. No code was copied.

## What it documents that the other upstreams do not

| Topic | Its state (its own evidence labels) | File |
|---|---|---|
| Entry word `+0x04`: `type = low byte`, `subtype = high byte`; bits 16-23 a structured byte of unknown meaning that propagates along reference edges | confirmed on its samples | `spec/D1_TIGER_PACKAGE_v24.md` |
| Resource-class map: structured tags, texture header / intermediate / payload, vertex and index buffers, shaders, samplers, Wwise banks and streams | mix of confirmed and source-derived | `spec/D1_RESOURCE_CLASSES.md` |
| GPU resource headers: vertex buffer (12 bytes), index buffer (24 bytes), PS4 Texture2D (0x3C bytes, marker and dimension fields), pixel shader | confirmed on a canonical package | `spec/D1_GPU_RESOURCES.md` |
| Texture storage: header → data directly, or header → intermediate → terminal payload; PS4 surface de-swizzling | working export on 30 textures | same, plus tools |
| Materials and shaders, skeletons and animation, entity models, world/map export | partial, sample-specific | `spec/D1_MATERIALS_SHADERS.md`, `D1_SKELETONS_ANIMATIONS.md`, `D1_ENTITY_MODELS.md`, `D1_WORLD_MAP_EXPORT.md` |
| Block flag bits beyond bit 0 (encryption selectors) | source-derived, **never observed** in its samples | package spec |
| Unknown-field ledger | maintained | `findings/UNKNOWN_FIELD_LEDGER.md` |

Its header table agrees with d1preservation's and with our reader, with
different naming (it calls `0x00` "version 24" and `0x02` "platform 7").

## Decompression

It reports that compressed blocks decode with **Oodle "3"**, using a
user-supplied `oo2core_3_win64.dll` (894,752 bytes, SHA-256 `682c0aad…fa62`),
calling the DLL's exported `OodleLZ_Decompress`. It states the DLL is never
committed. On its samples every tested compressed block decoded to the full
0x40000 bytes and produced coherent data that went on to yield valid textures
and geometry.

This is the first upstream evidence that a stock Oodle DLL decodes these
blocks, which is the simplest route to reading the 73.2% of blocks we cannot
read. It was **not reproduced here** (no such DLL is present), and the DLL is
proprietary: it must come from software you own, and stays out of git.

## Executable material

It has notes on a PS4 executable (renderer first pass, map/spawn first pass,
metadata and RTTI) and large generated evidence files labelled for PS4 01.33.
It commits no executable bytes, and its text does not include the SHA-256
values that D1 Reimagined pins, so it cannot be tied to the exact 01.33 image
from the repository alone.

## Verified here against the supplied data

Checked by `pb_tests --gamedata` over all 2,105 packages (class counts from
tables) and a 132-package sample (magic bytes of every readable entry):

| Claim | Result |
|---|---|
| `type:subtype` split of the `+0x04` word produces a small, structured set of classes | **Holds**: 32 distinct classes across 6,558,338 entries |
| 8:21 is a Wwise stream | **Holds**: 37,207 of 37,207 readable entries of 4+ bytes begin with `RIFF` (one further entry is under 4 bytes) |
| Header/data classes come in pairs (32:N header ↔ 1:N data) | **Consistent**: counts match closely for every pair (e.g. 32:4 = 397,829 vs 1:4 = 398,017; 32:2 = 893 vs 1:2 = 893) |
| Texture two-hop chain 32:1 → 65:1 → 5:1 | **Consistent** in counts (65:1 = 100,465; 5:1 = 101,669), not checked edge-by-edge |

Estate-wide class counts (entries with data):

| Class | Count | Label (theirs unless noted) |
|---|---:|---|
| 16:0 | 3,387,198 | structured tag |
| 8:21 | 642,931 | Wwise stream |
| 1:4 / 32:4 | 398,017 / 397,829 | vertex buffer data / header |
| 32:1 | 235,203 | Texture2D header |
| 1:6 / 32:6 | 174,944 / 174,852 | index buffer data / header |
| 0:20 | 163,192 | Wwise bank |
| 0:0 | 121,678 | *unlabelled* |
| 128:0 | 109,958 | global tag |
| 32:8 / 1:8 | 102,528 / 99,684 | pixel shader header / data |
| 5:1 / 65:1 | 101,669 / 100,465 | texture payload / intermediate |
| 1:1 | 70,149 | Texture2D data |
| 3:1 | 55,486 | *unlabelled* |
| 32:9 / 1:9 | 54,680 / 54,392 | vertex shader header / (data, unlabelled by them) |
| 32:7 / 1:7 | 54,388 / 54,424 | GPU subtype 7 header / data |
| 32:2 / 1:2 | 893 / 893 | cube texture header / data |
| 32:11, 1:11, 32:12, 1:12, 32:18, 1:18 | 693, 693, 556, 556, 126, 126 | *unlabelled* |
| 8:0 | 79 | *unlabelled by them*; readable samples begin with `CRID` (CRI movie), labelled here |
| 32:3 / 1:3 | 24 / 24 | Texture3D header / data |
| 0:19 | 8 | Wwise init bank |

Not verified here: everything that needs decompressed data (GPU header
layouts, textures, geometry, materials, skeletons), and the 0:20 = `BKHD`
bank magic (no uncompressed 0:20 entry fell in the sample).

## Reuse classification

| Item | Class | Note |
|---|---|---|
| Format facts in `spec/` | **A as specification**, after local verification | independent C++ implementation only |
| Python/Rust tools | **C** (reference) | unlicensed; cannot be copied or adapted |
| Evidence JSON, knowledge records | **C** | sample-specific |
| Oodle bridge (`linoodle_min.cpp`) | **D** for us | Linux PE-loader workaround; on Windows the DLL would simply be loaded |
