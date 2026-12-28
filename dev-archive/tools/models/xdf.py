"""A pack (.XDF): the list of files it holds pieces of, the pieces, and the unpacked bytes behind them.

Header: u32 0x101 (tells the byte order), u32 size of the names, the names; u32 count of files, 24 bytes each (name at,
first piece, last piece, size, file time u64); u32 count of pieces, 20 bytes each (id, file, size, place in the file, place
in the unpacked bytes). Then zlib streams one after the other. A pack holds only the pieces the game reads."""
import os
import struct
import sys
import zlib


def parse(path):
    with open(path, "rb") as f:
        d = f.read(1 << 20)
        for e in (">", "<"):
            ver, names_size = struct.unpack_from(e + "II", d, 0)
            if ver == 0x101:
                break
        else:
            raise ValueError("not a pack: " + os.path.basename(path))
        names, p = d[8:8 + names_size], 8 + names_size
        count, = struct.unpack_from(e + "I", d, p)
        p += 4
        files = []
        for _ in range(count):
            at, first, last, size, _time = struct.unpack_from(e + "IIIIQ", d, p)
            p += 24
            files.append((names[at:names.index(b"\0", at)].decode("latin1"), first, last, size))
        count, = struct.unpack_from(e + "I", d, p)
        p += 4
        if p + 20 * count > len(d):
            f.seek(0)
            d = f.read(p + 20 * count)
    pieces = [struct.unpack_from(e + "5I", d, p + 20 * i) for i in range(count)]
    return files, pieces, p + 20 * count


def unpack(path):
    files, pieces, at = parse(path)
    with open(path, "rb") as f:
        f.seek(at)
        d = f.read()
    out, pos = bytearray(), 0
    while pos < len(d):
        z = zlib.decompressobj()
        out += z.decompress(d[pos:])
        pos = len(d) - len(z.unused_data)
        if not z.eof:
            break
    return files, pieces, bytes(out)


if __name__ == "__main__":
    for name, first, last, size in parse(sys.argv[1])[0]:
        if len(sys.argv) < 3 or sys.argv[2].lower() in name.lower():
            print("%10d  %s" % (size, name))
