# Executable Source Options

Status date: 2026-11-29. This evaluates where the executable described in
`EXECUTABLE_DEPENDENCY.md` could lawfully come from. It is an assessment, not
legal advice, and the law on console software differs by country.

Ground rules for this project:

* It does not defeat console encryption, DRM or security, and does not give
  instructions for doing so.
* It does not provide, fetch or accept executables or firmware modules from
  third parties.
* A file only counts once `tools/validate_executable.py` has examined it.

## Summary

| # | Candidate | Could it yield a usable file? | Confidence it resolves the dependency |
|---|---|---|---|
| 1 | The complete dump your packages archive was made from | Yes, if it exists | **High if you have it** |
| 2 | Your own console and your own copy, dumped by you | Possibly; outside what this project does | Medium, with significant caveats |
| 3 | Official update or install packages from Sony's servers or your disc | No, not on their own | **Low** |
| 4 | A PS4 system backup | No | **Very low** |
| 5 | The rights holders (Bungie / Sony) | Only by their decision | Very low |
| 6 | Preservation projects and their communities | No; they do not share game files | None |
| 7 | Downloads from the internet | Not acceptable | Excluded |

## 1. The complete dump behind the supplied archive

* **What it may provide:** `eboot.bin`, `sce_sys/param.sfo`, `sce_module/` and
  the other files that sit beside `packages/` in a game folder.
* **Evidence:** the supplied archive is exactly the contents of a `packages/`
  folder: 2,105 `.pkg` files and nothing else, with file dates preserved from
  the original builds. Upstream's documented layout puts the executable one
  level above that folder. Whoever produced the archive had, at that moment,
  access to the folder containing it.
* **Limitations:** unknown whether those files were kept, and unknown what
  form they are in. A copy taken from a console's storage without decryption
  would be a signed container whose contents may not be readable.
* **Legal/access:** this is your own copy of your own game.
* **Validation:** run `tools/validate_executable.py` on `eboot.bin` and
  `param.sfo`; compare with the pinned hashes.
* **Confidence:** high that this is the right place to look; unknown whether
  the files exist.

## 2. Your own console and your own copy of the game

* **What it may provide:** the executable, title metadata and console system
  modules, taken from hardware and a game you own.
* **Evidence:** this is how both upstream projects obtained theirs. They
  document a procedure for a console on particular older firmware.
* **Limitations and considerations:**
  * That procedure depends on running unofficial software on the console,
    which works by getting around the console's security. This project does
    not perform, assist with or document that step, and your own brief
    excludes defeating console security.
  * Whether doing so is lawful depends on where you live; several
    jurisdictions restrict circumventing technical protection even for
    software you own. That is a question for you and, if needed, a lawyer.
  * It requires specific hardware and firmware and carries a risk to the
    console.
* **Validation:** as for option 1.
* **Confidence:** medium that it would produce matching files (upstream's
  hashes came from this route); it is listed for completeness, not as a
  recommendation.

## 3. Official packages from Sony's servers or the disc

* **What it may provide:** the game's install and update packages in the form
  Sony distributes them.
* **Evidence:** PS4 updates are distributed as install packages; d1preservation
  mentions a downloader for the official patch chain.
* **Limitations:** these packages are encrypted for consoles. The executable
  inside is not readable on a PC, so on their own they do not give a file this
  project can use. They can still be useful as an *integrity reference*: sizes
  and version metadata of an official update can be compared with what you
  hold.
* **Legal/access:** downloading the official update for a game you own is
  ordinary use; opening it on a PC is not something this project does.
* **Validation:** `tools/validate_executable.py` identifies such a file as
  `ps4-install-pkg` and reports that it is not analysis-ready.
* **Confidence:** low.

## 4. A PS4 system backup

* **What it may provide:** a copy of console storage made with the console's
  backup feature.
* **Limitations:** backups are encrypted and intended only for restoring to a
  console. A normal backup does **not** contain a usable, readable executable.
* **Confidence:** very low.

## 5. The rights holders

* **What it may provide:** in principle, an officially released PC build or
  permission to use particular files.
* **Evidence:** none. There is no official PC release of Destiny 1 and no
  public statement offering executables for preservation.
* **Limitations:** entirely at their discretion.
* **Confidence:** very low. Asking costs nothing and is the only route that
  would also settle distribution questions.

## 6. Preservation projects and communities

* **What they provide:** documentation, tooling, and the pinned hashes used to
  validate your own files.
* **Evidence:** each upstream states it ships no game files and cannot share
  them (D1 Reimagined: "Nobody here can share them").
* **Confidence as a source of the file:** none. Their value is knowledge.

## 7. Downloads from the internet

Excluded. A decrypted game executable or console firmware module obtained from
a file-sharing site or an unknown party is unlicensed copyrighted material,
and an unverified executable is also a security risk. This project will not
fetch or use one. If you already hold a file of unknown origin, the validation
tool can tell you whether its hash matches a pinned image, but a hash match
does not make an unlawfully obtained copy lawful.

## Other platforms

The same game shipped on PS3, Xbox 360 and Xbox One. Their executables are
different programs for different systems, are protected in comparable ways,
and would not satisfy this dependency. Upstream uses an Xbox One executable
only as a cross-check for analysis.

## Recommended next step

Check option 1 first: look for the folder the `packages` archive was created
from, and for `eboot.bin`, `sce_sys` and `sce_module` beside it. If you find
them, place them under `gamedata\` and run the validation workflow.
