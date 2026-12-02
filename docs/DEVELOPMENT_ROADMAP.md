# Development Roadmap

Status date: 2026-11-29. A milestone is marked done only when its acceptance
test passes reproducibly. Work is grouped by what it is blocked on.

## Milestones

| # | Milestone | State |
|---|---|---|
| 1 | Integrated development baseline | **Done** |
| 2 | Native Windows application | **Done** |
| 3 | Resource inspection | **Partly done**: container, integrity, entry classes, named tags, uncompressed extraction. Texture/model inspection blocked on decompression |
| 4 | First native 3D scene | **Partly done**: camera, lighting, geometry, movement with original placeholder content; no textures or game assets |
| 5 | Gameplay foundation | Not started |
| 6 | Destiny compatibility | Not started |

## Two external dependencies

| Dependency | Status | Unblocks | Document |
|---|---|---|---|
| **Game executable** (`eboot.bin`, `eboot.elf`), title metadata, console system modules | **Not acquired** | booting the original game through the emulator route; executable analysis; upstream's decompression route | `EXECUTABLE_DEPENDENCY.md`, `EXECUTABLE_SOURCE_OPTIONS.md`, `EXECUTABLE_VALIDATION.md` |
| **Oodle decoder** for the 73.2% of blocks that are compressed | **Not available** | reading textures, meshes, shaders, tags, banks | below |

They are independent: a stock Oodle DLL needs no executable, and the
executable route needs no Oodle DLL.

### Oodle options

| Option | What it takes | State of evidence |
|---|---|---|
| **A. Stock Oodle DLL** (`oo2core_3_win64.dll`), loaded at run time if you supply it | the DLL from software you own; an optional loader in `pb_assets` | lizardpeter/destiny-1 reports this decodes D1 blocks and went on to export textures and geometry. **Not reproduced here.** The DLL is proprietary: never committed or redistributed |
| **B. The game's own decoder** run offline from the executable (upstream `d1-oracle oodle`) | the matching executable | upstream reports success; blocked here on the executable |
| **C. Clean-room decoder** | substantial reverse-engineering | not started; validation is possible because block SHA-1s and entry sizes give independent checks |

Recommendation: A, with the loader written so that the project builds and all
tests pass without the DLL.

## Blocked work

| Work | Blocked on |
|---|---|
| Boot attempt of the original game on PC (`PC_ROUTE.md`) | executable, `param.sfo`, system modules; plus three machine changes needing your approval |
| Ghidra project and function map for 01.33 | executable |
| Any rehosting or recompilation of the original program | executable |
| Texture, mesh, shader, material, skeleton and tag decoding | Oodle decoder |
| Importing any game asset into the native renderer | Oodle decoder |
| World layout, placement and streaming of game content | Oodle decoder |

## Unblocked work (needs nothing from outside)

Ordered by value to the rest of the plan.

**Asset metadata inspection**

1. Persistent catalog: one row per entry (package, index, class, size,
   compressed?, reference target) written under `research/findings/catalog/`,
   plus the cross-package reference graph. Tables alone are enough.
2. Audio inspection: parse the RIFF/WAVE `fmt ` chunk of readable Wwise stream
   entries (codec id, channels, sample rate, duration) and list them. 37,207
   such entries were readable in a 132-package sample.
3. Movie inspection: identify and list the CRI movie entries (79 estate-wide).
4. Class-tag census for structured tags (16:0), to see which schema classes
   dominate before any can be decoded.
5. Optional Oodle loader interface with a stub backend and tests, so option A
   becomes a drop-in.

**Renderer foundation**

6. Texture support: default-heap uploads, SRV descriptor heap, samplers,
   block-compressed formats; tested with generated textures.
7. Indexed mesh import from an intermediate format (glTF-like), so that
   exported geometry can be shown the moment it exists.
8. Debug text and a minimal UI layer; in-app package browser on top of it.
9. Resource lifetime management and GPU upload queue.
10. Exercise the D3D12 debug layer in the smoke tests when it is installed.

**Application, input, diagnostics**

11. Input action mapping with rebinding and a saved configuration file.
12. Windowed/borderless/fullscreen switching and display selection.
13. Frame-time capture and a performance overlay.
14. CMake presets; install/package step.

**Simulation groundwork (original code, no game data)**

15. Character controller with collision against static geometry.
16. First- and third-person camera rigs.
17. Entity/component storage on the fixed-step clock.
18. Save-file skeleton in `src/persistence`.

**Test fixtures**

19. Scene description format for placeholder scenes and golden-image tests.
20. Automated cross-check: build upstream `d1-pkg` and compare its totals with
    our reader as a ctest.

## After decompression is available

21. Verify lizardpeter's documented GPU header layouts (vertex 12 bytes, index
    24 bytes, PS4 Texture2D 0x3C bytes with its marker and dimension fields)
    on the supplied data before relying on any of them.
22. Texture chain (header → intermediate → payload) and PS4 surface layout.
23. Static meshes, then materials; then skeletons and animation.
24. Structured tags and the world/map graph.

## Scope note

No upstream contains an engine or gameplay code, and mission scripts were
server-side. Getting the original game running on PC is the emulator route in
`PC_ROUTE.md`, which is blocked on the executable. The native application in
`src/` is an independent runtime and inspection tool; it does not run the
original game.
