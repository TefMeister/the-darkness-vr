"""dk_water.py -- does the water move with the rest of the picture when the head turns? (F-586, 2026-12-24)

    python dk_place.py <test copy> NY3_Mansion rtv <picture prefix> --at 3 --keep      first
    python dk_water.py <picture prefix> [seconds to wait first, default 0] [view ...]  then this, about 20 s a view
    python dk_water.py --files <picture prefix>                                        only measure the pictures again

Turns the pretend head left and right in small steps (still at each step, so no lag can show), a picture at each. A pure turn moves everything in one row of the picture by the same amount,
near or far. So per band of rows (sky, horizon, water, ground) it prints how many pixels the picture went sideways from one
step to the next: a band that goes another way than its neighbours is drawn for another view. The simulator's picture is ONE
eye. On NY3_Mansion wait 75 s: before the eclipse the sea is white and nothing in it can be followed.
Views (default "ours"): ours = the headset's wide view; own = the game's own; tall = our height, no sideways trim;
fixed / before = ours, with and without the cure for the mirror picture (from b098).
Head angles are radians, + = left."""
import glob, os, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import numpy as np
from PIL import Image

STEPS = [-0.15, -0.10, -0.05, 0.0, 0.05, 0.10, 0.15]
VIEWS = {"ours": {"view.auto": 1}, "fixed": {"view.auto": 1, "view.mirror_fix": 1}, "before": {"view.auto": 1, "view.mirror_fix": 0},
         "own": {"view.auto": 0, "view.fov": 0, "view.zx": 1, "view.zy": 1},
         "tall": {"view.auto": 0, "view.fov": 117.46, "view.zx": 1, "view.zy": 1}}
BANDS = 10
SETTLE_S = 0.9


def grey(path):
    return np.asarray(Image.open(path).convert("L")).astype(float)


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
    print("  rows are bands from the top (horizon about the middle); one column per step of the head; then their mean", flush=True)
    pics = [grey(p) for p in paths]
    h = pics[0].shape[0] // BANDS
    for k in range(BANDS):
        got = [shift(p[k * h:(k + 1) * h], q[k * h:(k + 1) * h]) for p, q in zip(pics, pics[1:])]
        print("  band %d  %s   mean %.1f" % (k, "  ".join("%4d (%.2f)" % g for g in got), np.mean([g[0] for g in got])), flush=True)


def main(prefix, wait, views):
    import dk_own as D
    import bridge_client as B
    import vb_sim
    D.head(); D.hands(); time.sleep(wait)
    with B.Bridge(B.resolve("darknessrecomp.exe")) as b:
        try:
            for v in views:
                for name, value in VIEWS[v].items():
                    b.set(name, value)
                time.sleep(1.0)
                print("view %s: tan %s x %s" % (v, b.get("view.tan_x"), b.get("view.tan_y")), flush=True)
                for i, y in enumerate(STEPS):
                    D.head(yaw=y); time.sleep(SETTLE_S)
                    vb_sim.screenshot("%s-%s-water%02d.png" % (prefix, v, i), 2.0)
                table(sorted(glob.glob("%s-%s-water??.png" % (prefix, v))))
        finally:
            b.set("view.auto", 1); D.head(); D.hands()


if __name__ == "__main__":
    a = sys.argv[1:]
    if not a:
        sys.exit(__doc__)
    if a[0] == "--files":
        table(sorted(glob.glob(a[1] + "-water??.png")))
    else:
        main(a[0], float(a[1]) if len(a) > 1 else 0.0, a[2:] or ["ours"])
