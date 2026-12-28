"""textures.py <name>...: a gun's colour texture as a .png in the output folder (to pick an area for a shape of our own).

The list of names is in the pack GameContext_Create; the biggest stored size of image number i lies loose in
AllTextures.00N.xtc.xt0 (or .xt1): u32 count, count x (u32 image number, u32 place); there 44 bytes (width at +12, height at
+16), then DXT1 blocks, plain order. Only DXT1 (the _D and most _S textures) is read. Needs numpy and Pillow."""
import os
import re
import struct
import sys

import numpy as np
from PIL import Image

import where
import xdf

HEAD = 44


def listed():
    """{name in small letters: (file without its ending, image number)}"""
    files, pieces, data = xdf.unpack(os.path.join(where.PACKS, "GameContext_Create.XDF"))
    out = {}
    for i, f in enumerate(files):
        if not re.search(r"alltextures\.\d+\.xtc$", f[0], re.I):
            continue
        for _id, own, size, _to, at in pieces:
            if own != i or size < 1000:
                continue
            d, o, number = data[at:at + size], 0, 0
            while (o := d.find(b"\xff\xff\xff\xff\0\0\0\0", o)) >= 0:
                n, = struct.unpack_from("<I", d, o + 8)
                if 0 < n < 80:
                    out[d[o + 12:o + 12 + n].decode("latin1").rstrip("\0 ").lower()] = (f[0].split("\\")[-1], number)
                    number += 1
                    o += 12 + n
                else:
                    o += 1
    return out


def dxt1(raw, w, h):
    b = np.frombuffer(raw, "<u2").reshape(-1, 4)
    def rgb(v):
        v = v.astype(int)
        return np.stack([(v >> 11) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31], -1)
    a, c, four = rgb(b[:, 0]), rgb(b[:, 1]), (b[:, 0] > b[:, 1])[:, None]
    table = np.stack([a, c, np.where(four, (2 * a + c) // 3, (a + c) // 2), np.where(four, (a + 2 * c) // 3, 0)], 1)
    bits = b[:, 2].astype(np.int64) | (b[:, 3].astype(np.int64) << 16)
    out = np.zeros((h, w, 3), np.uint8)
    for i in range(16):
        out[i // 4::4, i % 4::4] = table[np.arange(len(b)), (bits >> (2 * i)) & 3].reshape(h // 4, w // 4, 3)
    return Image.fromarray(out)


def load(name, names):
    file, number = names[name.lower()]
    for ending in (".xt0", ".xt1"):
        with open(os.path.join(where.TEXTURES, file + ending), "rb") as f:
            n, = struct.unpack("<I", f.read(4))
            r = struct.unpack("<%dI" % (2 * n), f.read(8 * n))
            place = dict(zip(r[::2], r[1::2])).get(number)
            if place is None:
                continue
            f.seek(place)
            w, h = struct.unpack_from("<II", f.read(HEAD), 12)
            return dxt1(f.read(w * h // 2), w, h)
    raise KeyError(name)


if __name__ == "__main__":
    all_names = listed()
    for name in sys.argv[1:]:
        if name.lower() not in all_names:
            print(name, ": not on the list; near:", [k for k in all_names if name.lower()[:6] in k][:8])
            continue
        image = load(name, all_names)
        image.save(where.out(name.lower() + ".png"))
        print(name, image.size)
