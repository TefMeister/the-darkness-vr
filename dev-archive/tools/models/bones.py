"""bones.py <name>...: which points of a gun hang on which bone, and where (finest level)."""
import collections
import struct
import sys

from mesh import M

MOST_BONES = 40


def bones(m, e):
    """BONEDEFORM: u32 n, n x (u8 0, u8 how many, u16 first), u32, pairs (u8 place in the bone list, u8 weight), then
    0xFFFFFFFE, u16 count, u16 0x8000 and the bone list. -> per point its pairs, and the bone list."""
    d, at, end = m.d, e[2], e[2] + e[3]
    n, = struct.unpack_from("<I", d, at)
    pairs = at + 8 + 4 * n
    listed = None
    for c in range(1, MOST_BONES):
        p = end - 2 * c - 4
        if struct.unpack_from("<HH", d, p) == (c, 0x8000) and d[p - 4:p] == b"\xfe\xff\xff\xff":
            listed = struct.unpack_from("<%dH" % c, d, p + 4)
            break
    out = []
    for i in range(n):
        _zero, k, first = struct.unpack_from("<BBH", d, at + 4 + 4 * i)
        out.append([(d[pairs + 2 * (first + j)], d[pairs + 2 * (first + j) + 1]) for j in range(k or 1)])
    return out, listed


if __name__ == "__main__":
    for name in sys.argv[1:]:
        m = M(name)
        print(name)
        for i, p in enumerate(m.pieces(m.top()[0][1])):
            vf, bd = m.find(p[1], "VERTEXFRAMES"), m.find(p[1], "BONEDEFORM")
            if vf is None or bd is None or m.cov(vf) < .98 or m.cov(bd) < .98:
                continue
            points = m.verts(vf)[1]
            pairs, listed = bones(m, bd)
            on = collections.defaultdict(list)
            for v, w in zip(points, pairs):
                on[listed[w[0][0]] if listed and w[0][0] < len(listed) else -1].append(v)
            print("  piece", i, "points", len(points), "on more than one bone", sum(len(w) > 1 for w in pairs))
            for b in sorted(on):
                lo_hi = [f(q[a] for q in on[b]) for a in range(3) for f in (min, max)]
                print("    bone %3d points %4d x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f" % ((b, len(on[b])) + tuple(lo_hi)))
