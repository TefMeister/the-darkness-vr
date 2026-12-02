"""dk_head_sweep.py <xs> <ys> <zs> [dwell s] -- move the pretend left hand over a grid and read heads.near0/near1/touches/joint/depth at each spot.
Prints the spots sorted by the nearest head. xs, ys, zs: comma lists of metres right / up / ahead of the eyes. 2026-12-02 (the b068 run). The game must run with VR Bench on; `dk_touch.py pass` after."""
import os, sys, time, itertools
BS = os.path.expanduser("~/github-backups/the-darkness-vr/dev-archive/build-scripts")
sys.path.insert(0, BS)
sys.path.insert(0, os.path.expanduser("~/github-backups/mcp-game-bridge-cubed/server"))
import dk_touch as T
import bridge_client as B

NAMES = "heads.near0 heads.near1 heads.touches heads.touching heads.joint heads.depth heads.moved"


def read(b):
    r = b.request("get " + NAMES)
    out = {}
    for line in str(getattr(r, "text", r)).splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            out[k.strip()] = v.strip().strip('"')
    return out


def main():
    xs = [float(v) for v in sys.argv[1].split(",")]
    ys = [float(v) for v in sys.argv[2].split(",")]
    zs = [float(v) for v in sys.argv[3].split(",")]
    dwell = float(sys.argv[4]) if len(sys.argv) > 4 else 0.8
    b = B.Bridge(B.resolve("darknessrecomp.exe"))
    rows = []
    for x, y, z in itertools.product(xs, ys, zs):
        T.hold(T.P.RIGHT, T.world((x, y, z)), dwell)
        d = read(b)
        rows.append((min(float(d.get("heads.near0", 999)) if float(d.get("heads.near0", -1)) >= 0 else 999,
                         float(d.get("heads.near1", 999)) if float(d.get("heads.near1", -1)) >= 0 else 999), x, y, z, d))
        print("%+.2f %+.2f %+.2f  n0 %s n1 %s touches %s touching %s joint %s depth %s moved %s" % (
            x, y, z, d.get("heads.near0"), d.get("heads.near1"), d.get("heads.touches"), d.get("heads.touching"),
            d.get("heads.joint"), d.get("heads.depth"), d.get("heads.moved")), flush=True)
    rows.sort(key=lambda r: r[0])
    print("NEAREST:")
    for r in rows[:5]:
        print("  %.1f at %+.2f %+.2f %+.2f" % (r[0], r[1], r[2], r[3]))


if __name__ == "__main__":
    main()
