"""Read-only inspection of the bootstrap package families.

For each matching package it reports: SHA-256 of the bytes inside the split
tar and of the extracted copy (must agree), container header metadata, table
integrity, entry class census, block statistics, the named-tag (symbol) table,
and a search of every byte that can be read without Oodle (uncompressed stored
blocks, resolved through the patch-layer chain) for executable-related markers.

Nothing is written except the JSON report given by --json.

Usage: python inspect_bootstrap.py <archive-dir> <packages-dir> [--json out.json]
"""
import collections, glob, hashlib, json, os, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from locate_in_split_tar import SplitFile  # noqa: E402

FAMILIES = ["ps4_bootstrap_01a3", "ps4_client_bootstrap_patchabl_0172", "ps4_client_bootstrap_unp3",
            "ps4_client_bootstrap_unp4", "ps4_client_bootstrap_unpatchable"]

# Byte patterns that would indicate executable material or references to it.
MARKERS = {
    "ELF magic (7f 45 4c 46)": b"\x7fELF",
    "PS4 SELF magic (4f 15 3d 1d)": b"\x4f\x15\x3d\x1d",
    "PS4 PKG magic (7f 43 4e 54)": b"\x7fCNT",
    "param.sfo magic (00 50 53 46)": b"\x00PSF",
    "text 'eboot'": b"eboot",
    "text '.prx'": b".prx",
    "text '.sprx'": b".sprx",
    "text '.elf'": b".elf",
    "text 'param.sfo'": b"param.sfo",
    "text 'sce_sys'": b"sce_sys",
    "text '/app0'": b"/app0",
}


def tar_members(sf):
    off = 0
    while off + 512 <= sf.total:
        hdr = sf.read(off, 512)
        if hdr == bytes(512):
            return
        name = hdr[0:100].split(b"\0", 1)[0].decode()
        size = int(hdr[124:136].split(b"\0", 1)[0].strip() or b"0", 8)
        yield name, off + 512, size
        off += 512 + ((size + 511) & ~511)


def sha256_range(sf, off, size):
    h = hashlib.sha256()
    while size > 0:
        chunk = sf.read(off, min(size, 1 << 22))
        h.update(chunk)
        off += len(chunk)
        size -= len(chunk)
    return h.hexdigest()


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 22), b""):
            h.update(chunk)
    return h.hexdigest()


def parse(path):
    with open(path, "rb") as f:
        d = f.read()
    h = d[:0x140]
    info = dict(
        magic=struct.unpack_from("<H", h, 0)[0], version=struct.unpack_from("<H", h, 2)[0],
        package_id=struct.unpack_from("<H", h, 4)[0], type_flag=struct.unpack_from("<H", h, 6)[0],
        guid=h[8:16].hex(), build_time=struct.unpack_from("<I", h, 0x10)[0],
        build_id=struct.unpack_from("<I", h, 0x18)[0], revision=struct.unpack_from("<I", h, 0x1C)[0],
        generation=struct.unpack_from("<H", h, 0x20)[0], language=struct.unpack_from("<H", h, 0x22)[0],
        build_string=h[0x24:0xA4].split(b"\0", 1)[0].decode("ascii", "replace"),
        size_field=struct.unpack_from("<I", h, 0x13C)[0], file_size=len(d))
    n_ent, off_ent = struct.unpack_from("<II", h, 0xB4)
    n_blk, off_blk = struct.unpack_from("<II", h, 0xD0)
    n_sym, off_sym = struct.unpack_from("<II", h, 0xEC)
    et, bt = d[off_ent:off_ent + n_ent * 16], d[off_blk:off_blk + n_blk * 32]
    st = d[off_sym:off_sym + n_sym * 0x44] if n_sym else b""
    info["tables_ok"] = dict(
        entries=hashlib.sha1(et).digest() == h[0xBC:0xD0],
        blocks=hashlib.sha1(bt).digest() == h[0xD8:0xEC],
        symbols=(n_sym == 0) or hashlib.sha1(st).digest() == h[0xF4:0x108])
    entries = []
    for i in range(n_ent):
        tag, word, loc = struct.unpack_from("<IIQ", et, i * 16)
        entries.append(dict(index=i, class_tag=tag, type=word & 0xFF, subtype=word >> 24,
                            block=loc & 0x3FFF, offset=((loc >> 14) & 0x3FFF) * 16,
                            size=(loc >> 28) & 0x3FFFFFFF))
    blocks = []
    for i in range(n_blk):
        o, s, gen, flags = struct.unpack_from("<IIHH", bt, i * 32)
        blocks.append(dict(offset=o, size=s, gen=gen, flags=flags, sha1=bt[i * 32 + 12:i * 32 + 32]))
    symbols = []
    for i in range(n_sym):
        tag, cls = struct.unpack_from("<II", st, i * 0x44)
        name = st[i * 0x44 + 8:i * 0x44 + 0x44].split(b"\0", 1)[0].decode("ascii", "replace")
        symbols.append(dict(tag=f"{tag:08x}", cls=f"{cls:08x}", name=name))
    return info, entries, blocks, symbols, d


def main(archive_dir, pkg_dir, json_out=None):
    parts = sorted(glob.glob(os.path.join(archive_dir, "packages.tar.[0-9][0-9][0-9]")))
    sf = SplitFile(parts)
    in_tar = {n: (o, s) for n, o, s in tar_members(sf) if any(n.startswith(f) for f in FAMILIES)}
    report = []
    data_by_name = {}
    parsed = {}
    for name in sorted(in_tar):
        parsed[name] = parse(os.path.join(pkg_dir, name))
        data_by_name[name] = parsed[name][4]

    for name in sorted(in_tar):
        off, size = in_tar[name]
        info, entries, blocks, symbols, data = parsed[name]
        h_tar = sha256_range(sf, off, size)
        h_file = sha256_file(os.path.join(pkg_dir, name))
        # Same (package id, language) chain, keyed by generation. The three
        # "unp*" variants share id 0x179 and generation 0; a file resolves its
        # own generation to itself first.
        chain = {}
        for other, p in parsed.items():
            if p[0]["package_id"] == info["package_id"] and p[0]["language"] == info["language"]:
                chain.setdefault(p[0]["generation"], other)
        chain[info["generation"]] = name

        classes = collections.Counter((e["type"], e["subtype"]) for e in entries if e["size"])
        comp = sum(1 for b in blocks if b["flags"] & 1)
        own = sum(1 for b in blocks if b["gen"] == info["generation"])
        other_flags = sorted({b["flags"] for b in blocks if b["flags"] not in (0, 1)})

        marker_hits = collections.Counter()
        plain_bytes = bad_hash = unresolved = 0
        for b in blocks:
            if b["flags"] & 1:
                continue
            src = chain.get(b["gen"])
            if src is None:
                unresolved += 1
                continue
            raw = data_by_name[src][b["offset"]:b["offset"] + b["size"]]
            if hashlib.sha1(raw).digest() != b["sha1"]:
                bad_hash += 1
                continue
            plain_bytes += len(raw)
            for label, pat in MARKERS.items():
                c = raw.count(pat)
                if c:
                    marker_hits[label] += c
        # Compressed stored bytes cannot be searched meaningfully, but the
        # whole file is still scanned for raw ELF/SELF headers at any offset.
        raw_file_hits = {label: data.count(pat) for label, pat in MARKERS.items()
                         if label.split()[0] in ("ELF", "PS4") and data.count(pat)}

        rec = dict(file=name, sha256_in_tar=h_tar, sha256_extracted=h_file,
                   hashes_match=h_tar == h_file, tar_data_offset=off, **info,
                   entries=len(entries), entries_with_data=sum(1 for e in entries if e["size"]),
                   logical_bytes=sum(e["size"] for e in entries),
                   blocks=len(blocks), blocks_compressed=comp, blocks_owned_by_this_file=own,
                   unusual_block_flags=other_flags,
                   classes={f"{t}:{s}": n for (t, s), n in sorted(classes.items(), key=lambda kv: -kv[1])},
                   named_tags=symbols,
                   searchable_plain_bytes=plain_bytes, plain_block_hash_failures=bad_hash,
                   plain_blocks_unresolved=unresolved,
                   marker_hits_in_plain_blocks=dict(marker_hits),
                   raw_file_magic_hits=raw_file_hits)
        report.append(rec)

        print(f"\n=== {name}")
        print(f"  sha256 (in tar)    {h_tar}")
        print(f"  sha256 (extracted) {h_file}  match={h_tar == h_file}")
        print(f"  container magic 0x{info['magic']:04x} version {info['version']}  id 0x{info['package_id']:04x}"
              f"  gen {info['generation']}  lang {info['language']}  type_flag {info['type_flag']}")
        print(f"  build {info['build_id']} rev {info['revision']}  \"{info['build_string']}\"")
        print(f"  size {info['file_size']} (field ok={info['size_field'] == info['file_size']})"
              f"  tables ok: {info['tables_ok']}")
        print(f"  entries {rec['entries']} ({rec['entries_with_data']} with data, {rec['logical_bytes']} logical bytes)")
        print(f"  blocks {len(blocks)}: {comp} compressed, {own} stored in this file; unusual flags {other_flags}")
        print(f"  classes: {rec['classes']}")
        print(f"  named tags: {len(symbols)}")
        for s in symbols[:60]:
            print(f"      {s['tag']} class {s['cls']}  {s['name']}")
        if len(symbols) > 60:
            print(f"      ... {len(symbols) - 60} more")
        print(f"  uncompressed bytes searched: {plain_bytes} (hash failures {bad_hash}, unresolved {unresolved})")
        print(f"  marker hits in uncompressed blocks: {dict(marker_hits) or 'none'}")
        print(f"  raw ELF/SELF/PKG magic anywhere in file: {raw_file_hits or 'none'}")

    if json_out:
        with open(json_out, "w") as f:
            json.dump(report, f, indent=1)
        print(f"\nreport -> {json_out}")


if __name__ == "__main__":
    args = sys.argv[1:]
    out = None
    if "--json" in args:
        i = args.index("--json")
        out = args[i + 1]
        del args[i:i + 2]
    main(args[0], args[1], out)
