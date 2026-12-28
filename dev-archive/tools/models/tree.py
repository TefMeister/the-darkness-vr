"""tree.py <name> [depth]: every entry of a data file (.xmd, .xsa: "MOS DATAFILE2.0") with place, size and how much of it the
packs hold. The way to learn a file nobody has read yet."""
import struct
import sys

import where


def walk(d, m, at, depth, most):
    while at:
        name = d[at:at + 24].split(b"\0")[0].decode("latin1")
        nxt, child, off, size, count, version = struct.unpack_from("<6I", d, at + 24)
        cov = sum(m[off:off + size]) / size if size else 1
        print("  " * depth + "%-18s at %#x size %d count %d version %#x covered %.2f" % (name, off, size, count, version, cov),
              d[off:off + size].hex() if 0 < size <= 64 else "")
        if child and depth < most:
            walk(d, m, child, depth + 1, most)
        at = nxt


if __name__ == "__main__":
    path = where.out(sys.argv[1])
    with open(path, "rb") as f:
        data = f.read()
    with open(path + ".mask", "rb") as f:
        mask = f.read()
    walk(data, mask, struct.unpack_from("<I", data, 24)[0], 0, int(sys.argv[2]) if len(sys.argv) > 2 else 9)
