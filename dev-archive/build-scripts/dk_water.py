"""dk_water.py -- does the water move with the rest of the picture when the head turns? (F-586, 2026-12-24)

    python dk_place.py <test copy> NY3_Mansion rtv <picture prefix> --at 3 --keep      first
    python dk_water.py <picture prefix> [seconds to wait first, default 0]             then this, about 40 s
    python dk_water.py --files <picture prefix>                                        only measure the pictures again

Turns the pretend head left and right in small steps (still at each step, so no lag can show), a picture at each, then the
same angles again while the head keeps turning. A pure turn moves everything in one row of the picture by the same amount,
near or far. So per band of rows (sky, horizon, water, ground) it prints how many pixels the picture went sideways from one
step to the next: a band that goes another way than its neighbours is drawn for another view. Left and right eye apart.
Head angles are radians, + = left."""
import glob, os, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import numpy as np
from PIL import Image

STEPS = [-0.30, -0.20, -0.10, 0.0, 0.10, 0.20, 0.30]
BANDS = 10
SETTLE_S = 0.9


def eyes(path):
    a = np.asarray(Image.open(path).convert("L")).astype(float)
    if a.shape[1] > a.shape[0] * 1.6:
        h = a.shape[1] // 2
        return a[:, :h], a[:, h: 2 * h]
    return (a,)


def shift(a, b):
    """how far b went sideways against a (pixels, + = right) and how sure (0 to 1), by phase correlation along the rows"""
    a = a - a.mean(axis=1, keepdims=True); b = b - b.mean(axis=1, keepdims=True)
    w = np.hanning(a.shape[1])
    fa, fb = np.fft.rfft(a * w, axis=1), np.fft.rfft(b * w, axis=1)
    x = (np.conj(fa) * fb).sum(axis=0)
    c = np.fft.irfft(x / (np.abs(x) + 1e-6), n=a.shape[1])
    k = int(np.argmax(c)); n = a.shape[1]
    return (k if k <= n // 2 else k - n), float(c[k])


def table(paths):
    for e in range(len(eyes(paths[0]))):
        print("eye", "LR"[e], " rows are bands from the top; one column per step", flush=True)
        pics = [eyes(p)[e] for p in paths]
        h = pics[0].shape[0] // BANDS
        for k in range(BANDS):
            got = [shift(p[k * h:(k + 1) * h], q[k * h:(k + 1) * h]) for p, q in zip(pics, pics[1:])]
            print("  band %d  %s" % (k, "  ".join("%5d (%.2f)" % g for g in got)), flush=True)


def main(prefix, wait):
    import dk_own as D
    import vb_sim
    D.head(); D.hands(); time.sleep(wait)
    try:
        for i, y in enumerate(STEPS):
            D.head(yaw=y); time.sleep(SETTLE_S)
            vb_sim.screenshot("%s-water%02d.png" % (prefix, i), 2.0)
        D.head(yaw=STEPS[0]); time.sleep(SETTLE_S)
        for i in range(8):                       # the head on the move, 0.6 rad there in about 4 s, a picture on the way
            t0 = time.time()
            while time.time() - t0 < 0.35:
                D.head(yaw=STEPS[0] + (i + (time.time() - t0) / 0.35) * 0.075); time.sleep(0.01)
            vb_sim.screenshot("%s-moving%02d.png" % (prefix, i), 2.0)
    finally:
        D.head(); D.hands()
    table(sorted(glob.glob(prefix + "-water??.png")))


if __name__ == "__main__":
    a = sys.argv[1:]
    if not a:
        sys.exit(__doc__)
    if a[0] == "--files":
        table(sorted(glob.glob(a[1] + "-water??.png")))
    else:
        main(a[0], float(a[1]) if len(a) > 1 else 0.0)
