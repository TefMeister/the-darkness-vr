"""dk_fingers.py -- the pretend left hand glided to a spot, with the fingers' readouts at each step (2026-12-17, DRK-043).

    python dk_fingers.py glide <r0> <u0> <f0> <r1> <u1> <f1> [steps 8] [dwell s 0.5] [names ...]
    python dk_fingers.py read [names ...]
    python dk_fingers.py smooth <r0> <u0> <f0> <r1> <u1> <f1> <metres a second> [hold s 1.0] [names ...]

glide: the right hand held as dk_parts.py holds it (15 cm right, 12 cm below the eyes, 38 cm ahead, pitched up 60),
the left hand moved in a straight line from (r0 u0 f0) to (r1 u1 f1), metres right / up / ahead of the eyes, the left
grip never squeezed. At each step it prints fingers.left / fingers.right (index, middle, ring, little, thumb as
"gap mm/bend degrees") and any further bridge names given. The controllers STAY (dk_touch.py pass frees them).
smooth: the left hand moved along the same kind of line at a steady speed (a new place every 10 ms), then held, then
the names read: a slow one (0.1) is a soft touch of a Darkness head, a fast one (2) a hit. A glide's steps are jumps
(each a hit by itself): use smooth for anything about how fast the hand came.
"""
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.expanduser("~/github-backups/mcp-game-bridge-cubed/server"))
import dk_touch as T  # noqa: E402
import bridge_client as B  # noqa: E402

BASE = ["fingers.left", "fingers.right"]


def read(b, names):
    r = b.request("get " + " ".join(names))
    out = {}
    for line in str(getattr(r, "text", r)).splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            out[k.strip()] = v.strip().strip('"')
    return out


def show(d, names):
    return "  ".join("%s=%s" % (n.split(".", 1)[1], d.get(n, "?")) for n in names)


def main(argv):
    if not argv:
        sys.exit(__doc__)
    b = B.Bridge(B.resolve("darknessrecomp.exe"))
    if argv[0] == "read":
        names = BASE + argv[1:]
        print(show(read(b, names), names))
        return
    if argv[0] == "smooth":
        p0 = [float(v) for v in argv[1:4]]
        p1 = [float(v) for v in argv[4:7]]
        speed = float(argv[7])
        rest = argv[8:]
        hold_s = 1.0
        if rest:
            try:
                hold_s = float(rest[0])
                rest.pop(0)
            except ValueError:
                pass
        names = BASE + rest
        dist = sum((p1[c] - p0[c]) ** 2 for c in range(3)) ** 0.5
        took = dist / speed if speed > 0 else 0.0
        pr = T.I.pose_from_ypr(T.P.RIGHT, 0.0, T.P.PITCH_DEG)
        t0 = time.time()
        while True:
            k = min(1.0, (time.time() - t0) / took) if took > 0 else 1.0
            p = tuple(p0[c] + (p1[c] - p0[c]) * k for c in range(3))
            pl = T.I.pose_from_ypr(T.world(p), 0.0, T.P.PITCH_DEG)
            inp = T.I.Input().mode(poses="set", buttons="set")
            inp.hand(T.S.HAND_RIGHT, grip=pr, aim=pr)
            inp.hand(T.S.HAND_LEFT, grip=pl, aim=pl, squeeze=0.0, trigger=0.0)
            T.I.write(inp)
            if time.time() - t0 >= took + hold_s:
                break
            time.sleep(0.01)
        print("%.2f m in %.2f s  %s" % (dist, took, show(read(b, names), names)), flush=True)
        return
    p0 = [float(v) for v in argv[1:4]]
    p1 = [float(v) for v in argv[4:7]]
    rest = argv[7:]
    steps = int(rest.pop(0)) if rest and rest[0].isdigit() else 8
    dwell = 0.5
    if rest:
        try:
            dwell = float(rest[0])
            rest.pop(0)
        except ValueError:
            pass
    names = BASE + rest
    for i in range(steps + 1):
        k = i / steps if steps else 1.0
        p = tuple(p0[c] + (p1[c] - p0[c]) * k for c in range(3))
        T.hold(T.P.RIGHT, T.world(p), dwell)
        print("%+.3f %+.3f %+.3f  %s" % (p[0], p[1], p[2], show(read(b, names), names)), flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
