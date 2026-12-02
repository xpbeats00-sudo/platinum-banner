"""Identify and validate a candidate game executable (or related file).

Read-only and non-circumventive: this tool inspects bytes that are already
readable. It does not decrypt, unwrap, patch or convert anything, and it never
writes to the input. Use it on a file you obtained lawfully from your own copy
of the game.

What it reports
  * size and SHA-256
  * container kind: plain ELF, PS4 SELF (signed container), PS4 install PKG,
    Tiger content package, param.sfo, or unknown
  * for ELF: class, byte order, machine, type, entry point, program headers
  * for param.sfo: TITLE_ID, CONTENT_ID, APP_VER, VERSION, CATEGORY
  * whether a known Destiny build label is readable in the file
  * comparison against the hashes pinned in D1 Reimagined's build registry
  * a verdict: MATCH / NOT A MATCH, and whether the file is analysis-ready

Usage:
  python validate_executable.py FILE [FILE ...] [--registry builds.json] [--json out.json]
"""
import hashlib
import json
import os
import re
import struct
import sys

DEFAULT_REGISTRY = os.path.join(
    os.path.dirname(os.path.abspath(__file__)), "..", "third_party", "d1reimagined-source",
    "ps4", "capture-rig", "builds.json")

ELF_MAGIC = b"\x7fELF"
SELF_MAGIC = b"\x4f\x15\x3d\x1d"       # PS4 signed ELF container
PS4_PKG_MAGIC = b"\x7fCNT"             # PS4 install package (Sony), NOT a Tiger package
SFO_MAGIC = b"\x00PSF"
TIGER_PKG_HEAD = struct.pack("<HH", 0x0018, 7)

# ET_* values. The 0xFExx values are Sony-specific PS4 ELF types.
ELF_TYPES = {1: "ET_REL", 2: "ET_EXEC", 3: "ET_DYN", 4: "ET_CORE",
             0xFE00: "ET_SCE_EXEC", 0xFE10: "ET_SCE_DYNEXEC", 0xFE18: "ET_SCE_DYNAMIC"}
ELF_MACHINES = {62: "x86-64", 3: "x86", 21: "PowerPC64", 183: "AArch64"}

# "56578.17.04.12.1251.evil" style labels.
BUILD_LABEL_RE = re.compile(rb"\b(\d{5})\.(\d{2})\.(\d{2})\.(\d{2})\.(\d{4})\.(live|evil)\b")


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:  # read-only
        for chunk in iter(lambda: f.read(1 << 22), b""):
            h.update(chunk)
    return h.hexdigest()


def identify(head):
    if head[:4] == ELF_MAGIC:
        return "elf"
    if head[:4] == SELF_MAGIC:
        return "ps4-self"
    if head[:4] == PS4_PKG_MAGIC:
        return "ps4-install-pkg"
    if head[:4] == SFO_MAGIC:
        return "param-sfo"
    if head[:4] == TIGER_PKG_HEAD:
        return "tiger-content-package"
    return "unknown"


def parse_elf(data):
    """Parse an ELF header and program headers. Returns a dict or raises ValueError."""
    if len(data) < 0x40 or data[:4] != ELF_MAGIC:
        raise ValueError("not an ELF")
    ei_class, ei_data, ei_version, ei_osabi = data[4], data[5], data[6], data[7]
    if ei_class != 2:
        return dict(elf_class="32-bit" if ei_class == 1 else f"unknown({ei_class})",
                    note="only 64-bit ELF is parsed in detail")
    end = "<" if ei_data == 1 else ">"
    (e_type, e_machine, _ver, e_entry, e_phoff, _shoff, _flags, _ehsize, e_phentsize,
     e_phnum, _shentsize, e_shnum, _shstrndx) = struct.unpack_from(end + "HHIQQQIHHHHHH", data, 0x10)
    info = dict(
        elf_class="64-bit", byte_order="little" if ei_data == 1 else "big",
        osabi=ei_osabi, type=ELF_TYPES.get(e_type, f"0x{e_type:04x}"), type_raw=e_type,
        machine=ELF_MACHINES.get(e_machine, f"unknown({e_machine})"), machine_raw=e_machine,
        entry=f"0x{e_entry:x}", program_headers=e_phnum, section_headers=e_shnum, segments=[])
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        if off + 56 > len(data):
            info["truncated_program_headers"] = True
            break
        p_type, p_flags, p_offset, p_vaddr, _paddr, p_filesz, p_memsz, _align = \
            struct.unpack_from(end + "IIQQQQQQ", data, off)
        if p_type == 1:  # PT_LOAD
            info["segments"].append(dict(
                vaddr=f"0x{p_vaddr:x}", offset=p_offset, filesz=p_filesz, memsz=p_memsz,
                flags="".join(c for c, b in (("r", 4), ("w", 2), ("x", 1)) if p_flags & b),
                in_file=p_offset + p_filesz <= len(data)))
    return info


def parse_sfo(data):
    """Parse a PS4 param.sfo. Returns {key: value}."""
    if len(data) < 20 or data[:4] != SFO_MAGIC:
        raise ValueError("not a param.sfo")
    _magic, _version, key_table, data_table, count = struct.unpack_from("<4sIIII", data, 0)
    out = {}
    for i in range(count):
        base = 20 + i * 16
        if base + 16 > len(data):
            break
        key_off, fmt, length, _max_len, data_off = struct.unpack_from("<HHIII", data, base)
        k_start = key_table + key_off
        k_end = data.find(b"\0", k_start)
        if k_end < 0:
            break
        key = data[k_start:k_end].decode("ascii", "replace")
        raw = data[data_table + data_off:data_table + data_off + length]
        if fmt == 0x0404 and len(raw) >= 4:
            out[key] = struct.unpack_from("<I", raw, 0)[0]
        else:
            out[key] = raw.split(b"\0", 1)[0].decode("utf-8", "replace")
    return out


def load_registry(path):
    """Return a list of (build_name, role, sha256, bytes, build_label) from builds.json."""
    known = []
    try:
        with open(path, encoding="utf-8") as f:
            reg = json.load(f)
    except OSError:
        return known
    for name, b in reg.get("builds", {}).items():
        for role, hk, sk in (("analysis image (ELF)", "eboot_sha256", "eboot_bytes"),
                             ("launch image (eboot.bin)", "launch_sha256", "launch_bytes")):
            if b.get(hk):
                known.append(dict(build=name, role=role, sha256=b[hk].lower(), bytes=b.get(sk),
                                  build_label=b.get("build_label"),
                                  package_version=b.get("package_version") or b.get("app_version"),
                                  title_id=b.get("title_id")))
    return known


def inspect(path, known):
    size = os.path.getsize(path)
    with open(path, "rb") as f:
        head = f.read(1 << 16)
    kind = identify(head)
    digest = sha256_file(path)
    rec = dict(file=path, size=size, sha256=digest, kind=kind)

    matches = [k for k in known if k["sha256"] == digest]
    rec["registry_matches"] = matches
    rec["size_matches"] = [k for k in known if k.get("bytes") == size and k["sha256"] != digest]

    if kind == "elf":
        with open(path, "rb") as f:
            data = f.read()
        rec["elf"] = parse_elf(data)
        labels = sorted({m.group(0).decode() for m in BUILD_LABEL_RE.finditer(data)})
        rec["build_labels_found"] = labels
        e = rec["elf"]
        segs = e.get("segments", [])
        rec["analysis_ready"] = bool(
            e.get("machine_raw") == 62 and segs and all(s["in_file"] for s in segs))
        rec["explanation"] = (
            "Plain 64-bit ELF with loadable segments present in the file. Analysis-ready "
            "only if it is also the expected build (see registry comparison)."
            if rec["analysis_ready"] else
            "ELF header is present but it is not a complete x86-64 image this tool can vouch for.")
    elif kind == "ps4-self":
        rec["analysis_ready"] = False
        rec["explanation"] = (
            "PS4 SELF: a signed container around an ELF. Whether its contents are encrypted "
            "cannot be decided from the header alone and this tool does not unwrap it. It is "
            "not an analysis-ready image; analysis tools need the plain ELF.")
    elif kind == "ps4-install-pkg":
        rec["analysis_ready"] = False
        rec["explanation"] = (
            "PS4 install package (Sony .pkg). Its contents are encrypted for a console; this "
            "is neither an executable nor a Tiger content package, and this tool does not "
            "open it.")
    elif kind == "param-sfo":
        rec["analysis_ready"] = False
        rec["sfo"] = parse_sfo(head if size <= len(head) else open(path, "rb").read())
        rec["explanation"] = "Title metadata file, not an executable."
    elif kind == "tiger-content-package":
        rec["analysis_ready"] = False
        rec["explanation"] = (
            "Tiger content package (game data container). Not an executable; inspect it with "
            "platinum_banner --package-info instead.")
    else:
        rec["analysis_ready"] = False
        rec["explanation"] = ("Unrecognised format. If this is meant to be the executable it "
                              "is not in a form this project can use.")

    if matches:
        m = matches[0]
        rec["verdict"] = f"MATCH: {m['build']} {m['role']} ({m['build_label']})"
    else:
        rec["verdict"] = "NOT A MATCH for any pinned image"
    return rec


def render(rec):
    lines = [f"file:      {rec['file']}",
             f"size:      {rec['size']} bytes",
             f"sha256:    {rec['sha256']}",
             f"kind:      {rec['kind']}"]
    if "elf" in rec:
        e = rec["elf"]
        lines.append(f"elf:       {e.get('elf_class')} {e.get('byte_order', '')} "
                     f"{e.get('machine', '')} {e.get('type', '')} entry {e.get('entry', '')}")
        for s in e.get("segments", []):
            lines.append(f"  load     vaddr {s['vaddr']} filesz {s['filesz']} memsz {s['memsz']} "
                         f"{s['flags']}{'' if s['in_file'] else '  (extends past end of file!)'}")
        lines.append(f"build labels readable in file: {rec['build_labels_found'] or 'none'}")
    if "sfo" in rec:
        for k in ("TITLE_ID", "CONTENT_ID", "APP_VER", "VERSION", "CATEGORY", "TITLE"):
            if k in rec["sfo"]:
                lines.append(f"  {k}: {rec['sfo'][k]}")
    lines.append(f"analysis-ready: {rec['analysis_ready']}")
    lines.append(f"note:      {rec['explanation']}")
    lines.append(f"verdict:   {rec['verdict']}")
    for k in rec["size_matches"]:
        lines.append(f"  (size equals {k['build']} {k['role']} but the hash differs: a different "
                     f"or altered file)")
    return "\n".join(lines)


def main(argv):
    registry, json_out, files = DEFAULT_REGISTRY, None, []
    it = iter(argv)
    for a in it:
        if a == "--registry":
            registry = next(it)
        elif a == "--json":
            json_out = next(it)
        else:
            files.append(a)
    if not files:
        print(__doc__)
        return 64
    known = load_registry(registry)
    if not known:
        print(f"warning: no pinned hashes loaded from {registry}", file=sys.stderr)
    results = []
    for path in files:
        if not os.path.isfile(path):
            print(f"file:      {path}\nverdict:   MISSING\n")
            results.append(dict(file=path, verdict="MISSING"))
            continue
        rec = inspect(path, known)
        results.append(rec)
        print(render(rec) + "\n")
    if json_out:
        with open(json_out, "w", encoding="utf-8") as f:
            json.dump(results, f, indent=1)
    # Exit 0 only if every file matched a pinned image.
    return 0 if results and all(str(r.get("verdict", "")).startswith("MATCH") for r in results) else 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
