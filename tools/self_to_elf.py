#!/usr/bin/env python3
"""Unwrap an UNENCRYPTED, uncompressed PS4 SELF (fake-signed "fSELF") into its plain ELF.

This performs no decryption. A SELF is a container: a header, a segment table, the original
ELF header and program headers, then the segment bytes. When every segment is stored in the
clear (no encrypted or compressed flag) the ELF is rebuilt by placing each segment back at
its program header's file offset. The tool refuses any SELF with an encrypted or compressed
segment.

Usage:
  python -I tools/self_to_elf.py INPUT.bin OUTPUT.elf [--info]

Verify the output with tools/validate_executable.py (pinned hashes).
"""
import struct
import sys

SELF_MAGIC = b"\x4f\x15\x3d\x1d"
ELF_MAGIC = b"\x7fELF"

# Segment entry flags (public PS4 SELF documentation).
F_ORDERED = 0x1
F_ENCRYPTED = 0x2
F_SIGNED = 0x4
F_COMPRESSED = 0x8
F_BLOCKED = 0x800
PT_SCE_VERSION = 0x6FFFFF01


def parse(data):
    if data[:4] != SELF_MAGIC:
        raise ValueError("not a PS4 SELF (bad magic)")
    header_size, meta_size = struct.unpack_from("<HH", data, 0x0C)
    file_size, = struct.unpack_from("<Q", data, 0x10)
    num_segments, flags = struct.unpack_from("<HH", data, 0x18)
    segs = []
    for i in range(num_segments):
        sflags, offset, csize, dsize = struct.unpack_from("<QQQQ", data, 0x20 + i * 0x20)
        segs.append(dict(index=i, flags=sflags, id=sflags >> 20, offset=offset, csize=csize, dsize=dsize))
    elf_off = 0x20 + num_segments * 0x20
    if data[elf_off:elf_off + 4] != ELF_MAGIC:
        raise ValueError(f"no ELF header at 0x{elf_off:x}")
    e_phoff, = struct.unpack_from("<Q", data, elf_off + 0x20)
    e_phentsize, e_phnum = struct.unpack_from("<HH", data, elf_off + 0x36)
    phdrs = []
    for i in range(e_phnum):
        p = struct.unpack_from("<IIQQQQQQ", data, elf_off + e_phoff + i * e_phentsize)
        phdrs.append(dict(index=i, type=p[0], flags=p[1], offset=p[2], vaddr=p[3], filesz=p[5], memsz=p[6]))
    return dict(header_size=header_size, meta_size=meta_size, file_size=file_size, flags=flags,
                segments=segs, elf_off=elf_off, e_phoff=e_phoff, e_phentsize=e_phentsize, phdrs=phdrs)


def convert(data, info):
    elf_off = info["elf_off"]
    phdrs = info["phdrs"]
    end = max(info["e_phoff"] + len(phdrs) * info["e_phentsize"],
              max((p["offset"] + p["filesz"] for p in phdrs), default=0))
    out = bytearray(end)
    # ELF header and program header table, as stored.
    head = info["e_phoff"] + len(phdrs) * info["e_phentsize"]
    out[:head] = data[elf_off:elf_off + head]
    for s in info["segments"]:
        if not s["flags"] & F_BLOCKED:
            continue  # not a file segment (e.g. version info)
        if s["flags"] & (F_ENCRYPTED | F_COMPRESSED):
            raise ValueError(f"segment {s['index']} is encrypted or compressed (flags 0x{s['flags']:x}); refusing")
        if s["id"] >= len(phdrs):
            raise ValueError(f"segment {s['index']} names program header {s['id']} of {len(phdrs)}")
        p = phdrs[s["id"]]
        n = min(s["dsize"], p["filesz"])
        if s["offset"] + n > len(data):
            raise ValueError(f"segment {s['index']} runs past the end of the SELF")
        out[p["offset"]:p["offset"] + n] = data[s["offset"]:s["offset"] + n]
    # The SCE version segment (PT 0x6fffff01) has no SELF segment entry; it is stored after the
    # SELF body, at the very end of the file.
    for p in phdrs:
        if p["type"] == PT_SCE_VERSION and p["filesz"]:
            tail_start = len(data) - p["filesz"]
            if tail_start < info["file_size"]:
                raise ValueError("version segment overlaps the SELF body")
            out[p["offset"]:p["offset"] + p["filesz"]] = data[tail_start:]
    return bytes(out)


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 64
    data = open(argv[0], "rb").read()
    info = parse(data)
    show = "--info" in argv
    if True:
        print(f"SELF: header 0x{info['header_size']:x}, meta 0x{info['meta_size']:x}, file size {info['file_size']}, "
              f"{len(info['segments'])} segments, ELF at 0x{info['elf_off']:x}, {len(info['phdrs'])} program headers")
        for s in info["segments"]:
            names = [n for b, n in ((F_ORDERED, "ordered"), (F_ENCRYPTED, "ENCRYPTED"), (F_SIGNED, "signed"),
                                    (F_COMPRESSED, "COMPRESSED"), (F_BLOCKED, "blocked")) if s["flags"] & b]
            print(f"  seg {s['index']}: id {s['id']:2} off 0x{s['offset']:08x} size 0x{s['dsize']:08x} {','.join(names)}")
    if show:
        for p in info["phdrs"]:
            print(f"  phdr {p['index']}: type 0x{p['type']:08x} off 0x{p['offset']:08x} filesz 0x{p['filesz']:08x}")
        return 0
    elf = convert(data, info)
    with open(argv[1], "wb") as f:
        f.write(elf)
    print(f"wrote {argv[1]}: {len(elf)} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
