"""Read-only scan of Tiger .pkg headers: emits one CSV row per package.

Only fields whose meaning is corroborated by the file itself are named:
  * pkg_id     (0x04 u16) equals the hex id in the file name
  * patch_id   (0x20 u32) equals the trailing number in the file name
  * build_id   (0x18 u32) equals the number embedded in the build string
  * build_str  (0x24, NUL-terminated ASCII)
  * timestamp  (0x10 u32) decodes to a date matching the build string date
Everything else is emitted raw (hex) and is NOT interpreted here.
"""
import csv, datetime, os, struct, sys

def scan(path):
    with open(path, "rb") as f:
        h = f.read(0x100)
    v0, v1, pkg_id, v3 = struct.unpack_from("<4H", h, 0)
    ts, = struct.unpack_from("<I", h, 0x10)
    build_id, = struct.unpack_from("<I", h, 0x18)
    patch_id, = struct.unpack_from("<I", h, 0x20)
    s = h[0x24:0xA4].split(b"\0", 1)[0].decode("ascii", "replace")
    return dict(file=os.path.basename(path), size=os.path.getsize(path),
                w00=f"{v0:04x}", w02=f"{v1:04x}", pkg_id=f"{pkg_id:04x}", w06=f"{v3:04x}",
                timestamp=ts,
                date=datetime.datetime.fromtimestamp(ts, datetime.timezone.utc).strftime("%Y-%m-%d") if ts else "",
                build_id=build_id, patch_id=patch_id, build_str=s)

def main(d, out):
    rows = [scan(os.path.join(d, n)) for n in sorted(os.listdir(d)) if n.endswith(".pkg")]
    with open(out, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0]))
        w.writeheader(); w.writerows(rows)
    print(len(rows), "packages ->", out)

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
