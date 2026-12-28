"""A model file (.xmd) put together by ext2.py: its pieces, points and triangles.

mesh.py <name>...: per detail level and piece the points, triangles, texture area, and the facing (signed volume: the game's
triangles run clockwise seen from outside, so a closed piece comes out negative)."""
import struct
import sys

import where


class M:
    def __init__(self, name):
        path = where.out(name if name.endswith(".xmd") else name + ".xmd")
        with open(path, "rb") as f:
            self.d = f.read()
        with open(path + ".mask", "rb") as f:
            self.m = f.read()
        bound = self.find(self.top()[0][1], "BOUND")
        self.bound = struct.unpack_from("<6f", self.d, bound[2])

    # an entry: (name, child, data at, size, count, version); 48 bytes in the file, the first at u32 byte 24
    def ents(self, at):
        while at:
            name = self.d[at:at + 24].split(b"\0")[0].decode("latin1")
            r = struct.unpack_from("<6I", self.d, at + 24)
            yield (name,) + r[1:]
            at = r[0]

    def top(self):
        """One EXTENDEDMODEL per detail level, the finest first."""
        return [e for e in self.ents(struct.unpack_from("<I", self.d, 24)[0]) if e[0] == "EXTENDEDMODEL"]

    def find(self, child, name):
        return next((e for e in self.ents(child) if e[0] == name), None)

    def cov(self, e):
        """The share of an entry's bytes that was in the packs."""
        return sum(self.m[e[2]:e[2] + e[3]]) / max(1, e[3])

    def pieces(self, child):
        """Every CLUSTER / VERTEXBUFFER below, in both forms of the file."""
        for e in self.ents(child):
            if e[0] in ("CLUSTER", "VERTEXBUFFER") and e[1]:
                yield e
            elif e[1] and e[0] != "SHADOWDATA":
                yield from self.pieces(e[1])

    def verts(self, e):
        """VERTEXFRAMES: (the piece's own box, the points). The points are packed against the MODEL's box, not the piece's."""
        o = e[2]
        if struct.unpack_from("<II", self.d, o) == (1, 0x205):
            o += 4
        own = struct.unpack_from("<6f", self.d, o + 8)
        b = self.bound
        n, = struct.unpack_from("<I", self.d, o + 48)
        q = struct.unpack_from("<%dH" % (3 * n), self.d, o + 52)
        return own, [tuple(b[a] + (b[a + 3] - b[a]) * q[3 * i + a] / 65535 for a in range(3)) for i in range(n)]

    def uvs(self, e):
        """TVERTEXFRAMES: u32 count, the area (4 floats), then u16 pairs packed against it."""
        n, u0, v0, u1, v1 = struct.unpack_from("<I4f", self.d, e[2])
        q = struct.unpack_from("<%dH" % (2 * n), self.d, e[2] + 20)
        return (u0, v0, u1, v1), [(u0 + (u1 - u0) * q[2 * i] / 65535, v0 + (v1 - v0) * q[2 * i + 1] / 65535) for i in range(n)]

    def tris(self, e):
        n = (e[3] - 4) // 6
        t = struct.unpack_from("<%dH" % (3 * n), self.d, e[2] + 4)
        return [t[3 * i:3 * i + 3] for i in range(n)]


def volume(points, tris):
    v = 0.0
    for a, b, c in tris:
        a, b, c = points[a], points[b], points[c]
        v += (a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) + a[2] * (b[0] * c[1] - b[1] * c[0])) / 6
    return v


if __name__ == "__main__":
    for name in sys.argv[1:]:
        m = M(name)
        print(name, "levels", len(m.top()), "box", [round(x, 2) for x in m.bound])
        for level, t in enumerate(m.top()):
            for i, p in enumerate(m.pieces(t[1])):
                vf, uv, tr = (m.find(p[1], k) for k in ("VERTEXFRAMES", "TVERTEXFRAMES", "TRIANGLES"))
                if vf is None or m.cov(vf) == 0:
                    continue
                own, points = m.verts(vf)
                line = "  level %d piece %d points %d covered %.2f" % (level, i, len(points), m.cov(vf))
                if uv is not None and uv[3] > 20 and m.cov(uv) > .99:
                    line += " texture area %s" % ([round(x, 3) for x in m.uvs(uv)[0]],)
                if tr is not None and m.cov(tr) > .99:
                    tris = m.tris(tr)
                    line += " triangles %d volume %.4f" % (len(tris), volume(points, tris))
                print(line)
