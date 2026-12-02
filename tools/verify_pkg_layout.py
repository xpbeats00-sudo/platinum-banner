"""Read-only check of the container layout documented upstream
(third_party/d1preservation/design/content-and-packages.md section 2, validated
there on PS4 app 01.29) against locally supplied packages.

Checks per file: magic/version, total size field, layout arithmetic, and the
SHA-1 of the entry / block / symbol tables against the header digests.
Also tallies block flags and entry counts. Writes nothing but a summary.
"""
import collections, hashlib, os, struct, sys

RU = lambda x: (x + 0x7FF) & ~0x7FF

def main(d):
    files = sorted(n for n in os.listdir(d) if n.endswith(".pkg"))
    c = collections.Counter()
    flags = collections.Counter()
    entries = blocks = 0
    bad = []
    for n in files:
        p = os.path.join(d, n)
        size = os.path.getsize(p)
        with open(p, "rb") as f:
            h = f.read(0x140)
            magic, ver = struct.unpack_from("<HH", h, 0)
            n_ent, off_ent = struct.unpack_from("<II", h, 0xB4); sha_ent = h[0xBC:0xD0]
            n_blk, off_blk = struct.unpack_from("<II", h, 0xD0); sha_blk = h[0xD8:0xEC]
            n_sym, off_sym = struct.unpack_from("<II", h, 0xEC); sha_sym = h[0xF4:0x108]
            total, = struct.unpack_from("<I", h, 0x13C)
            sig_off, = struct.unpack_from("<I", h, 0xB0)
            ok = lambda k, v: (c.update([k + (":ok" if v else ":FAIL")]), v or bad.append((n, k)))
            ok("magic0018_ver7", magic == 0x18 and ver == 7)
            ok("size_field", total == size)
            ok("sig_off_0x800", sig_off == 0x800)
            ok("zero_0x108_0x13c", h[0x108:0x13C] == bytes(0x34))
            ok("entry_off", off_ent == 0x1000 + RU(n_sym * 0x44))
            ok("block_off", off_blk == off_ent + RU(n_ent * 16))
            f.seek(off_ent); et = f.read(n_ent * 16)
            f.seek(off_blk); bt = f.read(n_blk * 32)
            ok("entry_sha1", hashlib.sha1(et).digest() == sha_ent)
            ok("block_sha1", hashlib.sha1(bt).digest() == sha_blk)
            if n_sym:
                f.seek(off_sym); st = f.read(n_sym * 0x44)
                ok("symbol_sha1", hashlib.sha1(st).digest() == sha_sym)
            else:
                c.update(["symbol_table:absent"])
        entries += n_ent; blocks += n_blk
        for i in range(n_blk):
            flags[struct.unpack_from("<H", bt, i * 32 + 10)[0]] += 1
    print("files", len(files), "entries", entries, "blocks", blocks)
    for k in sorted(c): print(f"  {k:28s} {c[k]}")
    print("block flags:", dict(flags))
    print("failures:", len(bad)); [print("  ", b) for b in bad[:20]]

if __name__ == "__main__":
    main(sys.argv[1])
