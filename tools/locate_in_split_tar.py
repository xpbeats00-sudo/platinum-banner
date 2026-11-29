"""Locate named members inside a split tar WITHOUT extracting or modifying it.

The archive parts (packages.tar.001, .002, ...) are a plain tar cut into
pieces. Member offsets are derived by walking the tar headers in order, reading
only each 512-byte header (seek past the data), so this is fast and read-only.
For every requested member it prints the logical offset, which part file(s)
hold it, and verifies the header name and checksum at that position.

Usage: python locate_in_split_tar.py <dir-with-parts> <name-substring> [...]
"""
import glob, os, sys


class SplitFile:
    def __init__(self, parts):
        self.parts = parts
        self.sizes = [os.path.getsize(p) for p in parts]
        self.total = sum(self.sizes)
        self.handles = [open(p, "rb") for p in parts]  # read-only

    def locate(self, off):
        for i, s in enumerate(self.sizes):
            if off < s:
                return i, off
            off -= s
        raise EOFError

    def read(self, off, n):
        out = b""
        while n > 0 and off < self.total:
            i, o = self.locate(off)
            h = self.handles[i]
            h.seek(o)
            chunk = h.read(min(n, self.sizes[i] - o))
            out += chunk
            off += len(chunk)
            n -= len(chunk)
        return out


def main(directory, needles):
    parts = sorted(glob.glob(os.path.join(directory, "packages.tar.[0-9][0-9][0-9]")))
    sf = SplitFile(parts)
    print(f"{len(parts)} parts, {sf.total} bytes total")
    off, members, hits = 0, 0, 0
    while off + 512 <= sf.total:
        hdr = sf.read(off, 512)
        if hdr == bytes(512):
            break
        name = hdr[0:100].split(b"\0", 1)[0].decode("utf-8", "replace")
        size = int(hdr[124:136].split(b"\0", 1)[0].strip() or b"0", 8)
        typeflag = hdr[156:157]
        stored = int(hdr[148:156].split(b"\0", 1)[0].strip() or b"0", 8)
        calc = sum(hdr[:148]) + 8 * 32 + sum(hdr[156:])
        if stored != calc:
            print(f"header checksum mismatch at {off}; stopping")
            return 1
        members += 1
        if any(n in name for n in needles):
            hits += 1
            p0, o0 = sf.locate(off + 512)
            p1, _ = sf.locate(off + 512 + max(size, 1) - 1)
            where = os.path.basename(parts[p0]) if p0 == p1 else \
                f"{os.path.basename(parts[p0])}..{os.path.basename(parts[p1])}"
            print(f"{name}\n    size {size}  type {typeflag!r}  header@{off}  data@{off+512}"
                  f"  in {where} (offset {o0} within first part)")
        off += 512 + ((size + 511) & ~511)
    print(f"walked {members} members; {hits} matched; end of archive at {off}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1], sys.argv[2:]))
