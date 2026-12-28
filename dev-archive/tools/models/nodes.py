"""nodes.py <name>: a model's bones: parent, resting place, children."""
import struct
import sys

from mesh import M

if __name__ == "__main__":
    m = M(sys.argv[1])
    skeleton = m.find(m.top()[0][1], "SKELETON")
    if skeleton is None:
        raise SystemExit("no skeleton")
    nodes, listed = m.find(skeleton[1], "NODES"), m.find(skeleton[1], "NODEINDICES")
    kids = struct.unpack_from("<%dH" % listed[4], m.d, listed[2])
    for k in range(nodes[4]):   # 34 bytes: u16 flags, 3 floats, u16 0, first child, children, parent, ...
        at = nodes[2] + 34 * k
        x, y, z = struct.unpack_from("<3f", m.d, at + 2)
        _zero, first, n, parent = struct.unpack_from("<4H", m.d, at + 14)
        up = parent if parent != 0xFFFF else "-"
        print("%3d parent %4s at %7.2f %7.2f %7.2f children %s" % (k, up, x, y, z, list(kids[first:first + n])))
