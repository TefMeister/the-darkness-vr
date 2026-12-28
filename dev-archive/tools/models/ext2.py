"""ext2.py PACK[+PACK...] name [name...]: put a file together from the pieces of several packs of one level.

<level>_Common+<level>_Precache together give what the game reads of a model. Writes the file and beside it a .mask (1 = this
byte was in a pack) into the output folder; the readers look at the mask, because the gaps are zeros."""
import os
import sys

import where
import xdf


def merge(packs, names):
    opened = [(p, xdf.unpack(os.path.join(where.PACKS, p + ".XDF"))) for p in packs]
    for name in names:
        buf = mask = None
        used = []
        for pack, (files, pieces, data) in opened:
            own = [i for i, f in enumerate(files) if f[0].lower() == name.lower()]
            if not own:
                continue
            size = files[own[0]][3]
            if buf is None:
                buf, mask = bytearray(size), bytearray(size)
            for _id, file, n, to, at in pieces:
                if file == own[0]:
                    buf[to:to + n] = data[at:at + n]
                    mask[to:to + n] = b"\1" * n
            used.append((pack, round(sum(mask) / len(mask), 3)))
        if buf is None:
            print(name, ": not in these packs")
            continue
        path = where.out(name.replace("/", "\\").split("\\")[-1].lower())
        with open(path, "wb") as f:
            f.write(buf)
        with open(path + ".mask", "wb") as f:
            f.write(mask)
        print(name, len(buf), used)


if __name__ == "__main__":
    merge(sys.argv[1].split("+"), sys.argv[2:])
