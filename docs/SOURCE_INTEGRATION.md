# Source Integration

Status date: 2026-11-29.

## Layout

```
third_party/                     git submodules, never edited
  d1reimagined-source/           github.com/p3n1cillin/d1reimagined-source @ 834bbbb (tag weekly-2026-11-22)
  d1preservation/                gitlab.com/aknumbers/d1preservation       @ 59ffd07
research/
  upstream-comparison/           per-repo audit reports
  findings/                      local measurements (catalog output is git-ignored)
src/  tests/  tools/  docs/      this project's own code and documentation
gamedata/                        git-ignored; extracted packages (read-only use)
packages.tar.0NN                 git-ignored; original archive, untouched
OpenSrcProjects/                 git-ignored; your earlier zip downloads, untouched
.venvs/                          git-ignored; build (cmake+ninja), d1r, d1p
```

* Upstream history, remotes, licence files and copyright notices are intact
  because the submodules are full clones pinned by commit in `.gitmodules`.
* Our work is on branch **`dev/native-port`**; `main` holds only the files that
  existed before this work plus `.gitignore`.
* Nothing has been pushed anywhere.

Fresh checkout: `git submodule update --init`, then `tools\build.ps1 -Test`.

## How upstream is used

| Use | Mechanism | Licence effect |
|---|---|---|
| Format and protocol knowledge | Read upstream docs/code; write independent C++ in `src/` with provenance comments | see below |
| Cross-checking our readers | Run upstream `d1-pkg` as a **separate process** and compare results | none on our code |
| Future local services (if wanted) | Run upstream Rust services as separate local processes | none on our code |
| Linking or porting upstream source into the runtime | **Not done** | would make the runtime GPL |

No upstream source file has been copied into `src/`, `tests/` or `tools/`.

## Licensing position — needs your decision

* Upstream code is GPL (mostly GPL-2.0-or-later). Linking it into, or porting
  it line-by-line into, `platinum_banner.exe` would require distributing the
  runtime under the GPL.
* `src/assets` is an independent implementation of *documented format facts*
  (offsets, sizes, encodings) taken from d1preservation's design document and
  re-verified on your data. Facts about a file format are generally not
  copyrightable, but that document sits in a repository whose licence grant
  for documentation is unclear (`ATTRIBUTION.md` and `design/licensing.md`
  disagree). This is a legal judgement, not an engineering one.
* **No licence has been chosen for this project yet**, and no `LICENSE` file
  was added. The lowest-risk choice, and the one that keeps direct reuse of
  upstream code possible later, is **GPL-2.0-or-later**. A permissive or
  proprietary licence is only tenable while reuse stays at the "facts and
  separate processes" level, and ideally with legal advice.

## Obligations already honoured

* Upstream notices preserved (submodules, unmodified).
* Credit recorded here and in source comments (`pb/package_header.h`).
* No game data, keys, or proprietary binaries in git (`.gitignore` covers
  `packages.tar.*`, `gamedata/`, `*.pkg`, `eboot.bin`, `*.elf`, `*.sfo`).
* No DRM or access control was bypassed: the supplied packages are not
  encrypted at the container level, and header signatures are neither forged
  nor needed for reading.

## Note on upstream agent-instruction files

Both upstream repositories ship `CLAUDE.md` / `AGENTS.md` files written for
their own Linux capture-rig workflow (launch scripts, console containment,
pseudonymous commit identity, and so on). They describe *those* projects and
are treated here as reference material only; they do not govern this project.
