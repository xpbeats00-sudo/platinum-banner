# Development Roadmap

Status date: 2026-11-29. Milestones follow the project brief. A milestone is
only marked done when its acceptance test passes reproducibly.

| # | Milestone | State |
|---|---|---|
| 1 | Integrated development baseline | **Done** |
| 2 | Native Windows application | **Done** |
| 3 | Resource inspection | **Partly done** — container level complete; texture/model inspection blocked (below) |
| 4 | First native 3D scene | **Partly done** — camera, lighting, geometry, movement with original placeholder content; no textures, no game assets |
| 5 | Gameplay foundation | Not started |
| 6 | Destiny compatibility | Not started |

## The blocker: Oodle 1.x

73.2% of all blocks in the supplied data are compressed with a pre-Kraken
Oodle codec (LZH / LZHLW / LZNIB family, per upstream's reading of the game's
own assert strings). Models, textures, maps and tables almost certainly live
behind it; what is readable today is mostly RIFF audio.

Neither upstream has a decoder. Options, for you to choose between:

| Option | What it takes | Trade-offs |
|---|---|---|
| **A. Licensed Oodle DLL** (`oo2core_3_win64.dll`-era, as used by the MIT-licensed `tiger-pkg` project upstream mentions) loaded at runtime if the user supplies it | You obtain the DLL from a product you own; we add an optional loader | Fastest. The DLL is proprietary: never committed, never redistributed. Whether that specific version decodes these 1.x streams must be tested, not assumed |
| **B. Upstream's route**: run the game's own decoder from a decrypted 56578 `eboot.elf` under Unicorn (`d1-oracle oodle`) as an offline conversion step | You supply the executable from your own dump | Works per upstream (not reproduced here). Offline tool only, GPL process, needs the exact executable; not something a native runtime should ship |
| **C. Clean-room decoder** for the specific codecs used | Substantial reverse-engineering and validation effort | No proprietary dependency; slowest; validation is possible because most payload classes carry a length header the entry table independently declares |

Recommendation: **A for progress, with B as an offline cross-check**, and
revisit C only if A cannot decode these streams. Nothing here bypasses DRM —
the container is unencrypted — but A and B both depend on files only you can
lawfully supply.

## Next steps that do not depend on that decision

1. **Milestone 3 remainder**
   * Identify the RIFF payload codec (inspect the WAVE `fmt ` chunk) and add
     audio metadata inspection; decide on a decoder.
   * Decode the symbol table (0x44-byte records; names → tags) — it is stored
     in the clear and is the first real naming information available.
   * Build a persistent catalog (entry → class tag, size, readable?) under
     `research/findings/catalog/` and histogram `class_tag` across the estate.
   * In-app package browser (needs a UI layer; see 2).
2. **Renderer**: texture support (default-heap uploads, samplers, SRV heap),
   a text/debug-UI layer, and resource lifetime management.
3. **Milestone 4 remainder / 5 groundwork** (all original code, no game data):
   character controller with collision against static geometry, third-/first-
   person camera, fixed-step simulation of entities, input action mapping
   with rebinding, save-file skeleton in `src/persistence`.
4. **Tooling**: CMake presets; a `cargo` wrapper script that builds upstream
   `d1-pkg` so the cross-check against our reader becomes an automated test.

## After decompression is available

5. Classify entries by `class_tag`; locate texture and static-mesh classes
   first (largest, most self-describing); document each format with a
   confidence level before importing it.
6. Intermediate representations → `pb_assets` importers → renderer.
7. World layout / placement data → scene management and streaming.
8. Milestone 6: Destiny-specific behaviour, strictly as verified.

## Honest scope note

Upstream contains no engine and no gameplay code; mission scripts were
server-side and are, per upstream, not recoverable from the client. A native
runtime that *plays Destiny 1 content* therefore means re-implementing the
engine's content formats and all gameplay behaviour. That is a multi-year
effort for a team, not something this roadmap promises. What it does commit
to is incremental, verified steps.
