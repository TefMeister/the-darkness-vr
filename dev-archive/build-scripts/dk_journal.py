"""dk_journal.py -- what does "black" come out as on the journal page? Works on every kept build (DRK-056, 2026-12-24).

    python dk_place.py <test copy> <map> <rtv|rov> <picture prefix> --at 3 --keep      first
    python dk_journal.py <picture prefix> [seconds to wait first]                      then this

Opens the journal with the game's own BACK button over the bridge (no VR button map needed), takes a picture from the
simulator and prints the four commonest colours: a right picture has (0 0 0) on top, the fault a grey, green or purple."""
import os, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_own as D            # noqa: F401  (puts the bridge and VR Bench on the path)
import bridge_client as B
import vb_sim
import numpy as np
from PIL import Image


def top(path, n=4):
    a = np.asarray(Image.open(path).convert("RGB")).astype(int)
    if a.shape[1] > a.shape[0] * 1.6:
        a = a[:, : a.shape[1] // 2]
    v, c = np.unique(a.reshape(-1, 3), axis=0, return_counts=True)
    o = np.argsort(-c)[:n]
    return "  ".join("(%d %d %d) %.0f%%" % (*v[i], c[i] * 100.0 / (a.shape[0] * a.shape[1])) for i in o)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    time.sleep(float(sys.argv[2]) if len(sys.argv) > 2 else 0)
    with B.Bridge(B.resolve("darknessrecomp.exe")) as b:
        print("back:", b.call("tap back").lines, flush=True)
        time.sleep(3.0)
        for k in range(2):
            p = "%s-journal%d.png" % (sys.argv[1], k)
            vb_sim.screenshot(p, 2.0)
            print(p.split("/")[-1], top(p), flush=True)
            time.sleep(1.0)
