"""dk_minute.py -- a picture of the left eye every few seconds, with the sky's mean colour, on any kept build (DRK-056).

    python dk_place.py <test copy> <map> <rtv|rov> <picture prefix> --at 3 --keep      first
    python dk_minute.py <picture prefix> [how many, default 12] [seconds between, default 4]

For comparing the same stretch of a level between builds: old builds take longer to be called "live" than new ones, so one
picture at a fixed moment can show another place. Prints seconds, the mean of the upper third (the sky, outdoors) and of
the whole picture."""
import os, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_own as D            # noqa: F401  (puts the bridge and VR Bench on the path)
import vb_sim
import numpy as np
from PIL import Image


def means(path):
    a = np.asarray(Image.open(path).convert("RGB")).astype(float)
    if a.shape[1] > a.shape[0] * 1.6:
        a = a[:, : a.shape[1] // 2]
    return a[: a.shape[0] // 3].mean((0, 1)), a.mean((0, 1))


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    n, step = int(sys.argv[2]) if len(sys.argv) > 2 else 12, float(sys.argv[3]) if len(sys.argv) > 3 else 4.0
    t0 = time.time()
    for i in range(n):
        time.sleep(max(0.0, t0 + i * step - time.time()))
        p = "%s-min%02d.png" % (sys.argv[1], i)
        vb_sim.screenshot(p, 2.0)
        sky, all_ = means(p)
        print("%5.1f s  sky %3.0f %3.0f %3.0f  whole %3.0f %3.0f %3.0f" % (time.time() - t0, *sky, *all_), flush=True)
