# Reusable Systems

Status date: 2026-11-29. What upstream gives the native port, mapped to the
four areas in the brief. Reuse classes are defined in `UPSTREAM_AUDIT.md`.

## A. Local services

| Upstream | What it is | Use for the native runtime |
|---|---|---|
| D1R `ps4/d1-server` crates: BAP framing, shadNet, `d1-mp`, account/character/inventory/vendor/activity responders | Stand-ins for retired online services, answering the **retail PS4 client's** wire protocol | **Reference (C/B).** A native runtime does not speak that protocol to itself. The data models (character, inventory, vendor, activity state) are a useful starting point for `src/persistence` and `src/gameplay`; the wire layer is not needed |
| Investment / vendor / activity table decoders | Parsers for content tables inside packages | **B.** Wanted for the asset pipeline once compressed entries can be read |

Not reused as code today. If local services are wanted later for comparison
runs, they stay separate GPL processes.

## B. Package and asset tools

| Upstream | Verified here? | Use |
|---|---|---|
| Container format spec (d1p `design/content-and-packages.md` §2) | Yes, 2,105/2,105 | Implemented natively: `src/assets` |
| `d1-pkg` (`info`, `entries`, `blocks`, `extract-block`, `verify`, `stats`, `manifest`) | Yes, ran on full estate | External cross-check tool. Our reader's totals match it exactly (6,558,338 entries with data; 705,460 / 964,151 blocks compressed) |
| Resource-type identification | **Does not exist upstream** (`class_tag` and the type word are opaque there too) | To be researched here |
| Texture / model / skeleton / animation / audio / material / shader decoders | **Do not exist upstream** | To be researched here |
| Oodle 1.x decode | Only by executing the game's own decoder from a 56578 `eboot.elf` under Unicorn | Not usable in a native runtime; see roadmap |

### What our native reader does today (verified)

* Parses the full header and entry/block tables; checks size field, layout
  arithmetic and entry/block/symbol table SHA-1s.
* Resolves blocks through the generation (patch-layer) chain and SHA-1 checks
  every stored block it reads.
* Reads entries stored in uncompressed blocks. In a 132-package sample:
  45,403 entries read (2.4 GiB), 37,207 of them RIFF; 340,861 need Oodle; zero
  hash or range failures.
* Extracted RIFF/WAVE entries are self-consistent (RIFF size field + 8 equals
  the entry size from the table).

### Format confidence register

| Structure | Confidence | Basis |
|---|---|---|
| Header fields named in `pb/package_header.h` | High | upstream disassembly evidence + 2,105/2,105 here |
| Entry record `loc` bit split; block record | High | all table hashes match; chain reads hash-verify; RIFF sizes agree |
| Tag ↔ (package id, entry index) | High (upstream), not independently exercised here | upstream 99.7% symbol agreement; our code only round-trips it |
| Header `0x06`, `0xa4`, `0xa8`; entry `+0x04`; block flag bits >0 | **Unknown** | carried raw, never interpreted |
| `class_tag` meaning | **Unknown** | only histogrammed |
| RIFF payload codec (the `fmt ` tag inside the WAVE entries) | **Not examined** | — |
| Anything inside compressed entries | **Unverified** | cannot be read yet |

## C. Reverse-engineering infrastructure

| Upstream | Use |
|---|---|
| `d1-eboot`, eboot atlas, Ghidra scripts, structured evidence conventions (`[C]/[O]/[I]/[U]` tags, "dead claims" sections) | **C.** Tools are pinned to specific executables we do not have. The evidence-tagging convention is worth adopting in our own format notes |
| Memory observation, tracing, replay (`d1-live`, `d1-replay`, `d1-trace`, capture rig) | **D** for the port (Linux + emulator/console only) |
| Regression fixtures | **C.** We generate synthetic fixtures in-test instead of copying theirs |

## D. Gameplay research

Upstream implements **no gameplay**. Character creation, inventory, vendors
and activity launch exist only as *server responses that satisfy the retail
client*. d1preservation states mission scripts were cloud-side and are not
recoverable from the client; D1 Reimagined's mission layer is a schedule of
opaque blobs plus an external, unlicensed script-restoration sidecar.

Usable as reference only: activity/destination identifier tables and ordering,
and the documented list of what the client needs before it will enter a world.
Enemy spawning, AI, weapons, traversal and cinematics must be original work
here, informed by content data once it is readable.
