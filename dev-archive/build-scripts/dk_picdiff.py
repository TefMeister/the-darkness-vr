"""dk_picdiff.py -- two pictures of the same still frame, compared eye by eye: a number, not an opinion.

  python dk_picdiff.py <picture A> <picture B> [--sbs] [--tolerance 2] [--allow 0.05] [--heat <out.png>]
  python dk_picdiff.py --selftest

A is the truth (today's way of drawing), B the new way. --sbs: the picture holds both eyes side by side;
each half is judged on its own. A pixel "differs" when any colour channel is more than --tolerance apart
(0-255). The verdict is EQUAL when at most --allow percent of an eye's pixels differ. Printed per eye:
the share of pixels that differ, the mean and the largest difference, the box that holds every differing
pixel, and an 8 x 4 map of where they are (each cell: percent of its pixels that differ, '.' = none).
--heat writes a picture of the differences (black = equal, brighter = further apart, x8).
Exit code: 0 all eyes EQUAL, 1 not, 2 the pictures cannot be compared.
Game-free: works on any two pictures of the same size.
"""
import sys

import numpy as np
from PIL import Image

COLS, ROWS = 8, 4
SELFTEST_SQUARE = (100, 10, 110, 20)   # the square the self-test changes: left, top, right, bottom
TOLERANCE = 2        # a colour channel this far apart (0-255) still counts as equal
ALLOW = 0.05         # percent of an eye's pixels that may differ and the eye is still EQUAL
HEAT_GAIN = 8        # the heat picture shows differences this many times brighter


def judge(a, b, tolerance, allow):
    """a, b: HxWx3 arrays. Returns a dict of numbers and the per-pixel largest channel difference."""
    d = np.abs(a.astype(np.int16) - b.astype(np.int16)).max(axis=2)
    over = d > tolerance
    share = 100.0 * over.mean()
    out = {"share": share, "mean": float(d.mean()), "max": int(d.max()), "equal": share <= allow, "box": None}
    if over.any():
        ys, xs = np.where(over)
        out["box"] = (int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1)
    h, w = over.shape
    out["map"] = [[100.0 * over[r * h // ROWS:(r + 1) * h // ROWS, c * w // COLS:(c + 1) * w // COLS].mean()
                   for c in range(COLS)] for r in range(ROWS)]
    return out, d


def show(name, res):
    print("%s: %s | %.3f%% of pixels differ | mean %.3f | largest %d | box %s"
          % (name, "EQUAL" if res["equal"] else "DIFFERENT", res["share"], res["mean"], res["max"],
             "%d,%d-%d,%d" % res["box"] if res["box"] else "none"))
    for row in res["map"]:
        print("    " + " ".join("%5s" % ("." if v == 0 else "%.1f" % v) for v in row))


def compare(path_a, path_b, sbs, tolerance, allow, heat):
    a = np.asarray(Image.open(path_a).convert("RGB"))
    b = np.asarray(Image.open(path_b).convert("RGB"))
    if a.shape != b.shape:
        print("cannot compare: A is %dx%d, B is %dx%d" % (a.shape[1], a.shape[0], b.shape[1], b.shape[0]))
        return 2
    w = a.shape[1]
    parts = [("left eye", 0, w // 2), ("right eye", w // 2, w)] if sbs else [("picture", 0, w)]
    ok = True
    whole = np.zeros(a.shape[:2], np.int16)
    for name, x0, x1 in parts:
        res, d = judge(a[:, x0:x1], b[:, x0:x1], tolerance, allow)
        whole[:, x0:x1] = d
        show(name, res)
        ok = ok and res["equal"]
    if heat:
        Image.fromarray(np.clip(whole * HEAT_GAIN, 0, 255).astype(np.uint8)).save(heat)
    return 0 if ok else 1


def selftest():
    rng = np.random.default_rng(7)
    a = rng.integers(0, 256, (64, 128, 3), dtype=np.uint8)
    checks = failed = 0

    def check(what, cond):
        nonlocal checks, failed
        checks += 1
        if not cond:
            failed += 1
            print("FAIL:", what)

    res, _ = judge(a, a.copy(), TOLERANCE, ALLOW)
    check("a picture equals itself", res["equal"] and res["share"] == 0 and res["box"] is None)
    b = a.copy()
    b[:, :, 0] = np.clip(b[:, :, 0].astype(np.int16) + 2, 0, 255)
    res, _ = judge(a, b, TOLERANCE, ALLOW)
    check("a difference inside the tolerance is equal", res["equal"] and res["max"] == 2)
    b = a.copy()
    x0, y0, x1, y1 = SELFTEST_SQUARE
    b[y0:y1, x0:x1] = 255 - b[y0:y1, x0:x1]
    b[y0:y1, x0:x1][np.abs(b[y0:y1, x0:x1].astype(np.int16) - a[y0:y1, x0:x1]) <= TOLERANCE] = 0
    res, d = judge(a, b, TOLERANCE, ALLOW)
    check("a changed square is found", not res["equal"])
    box = res["box"]
    check("the box holds the square", box is not None and box[0] >= x0 and box[2] <= x1 and box[1] >= y0 and box[3] <= y1)
    check("the map puts it top right", res["map"][0][6] > 0 and res["map"][3][0] == 0)
    check("the share is about the square", 0.5 < res["share"] <= 100.0 * 100 / (64 * 128) + 0.001)
    left_only = a.copy()
    left_only[0:8, 0:8] = 0
    left_only[0:8, 0:8][a[0:8, 0:8] <= 2] = 255
    r_left, _ = judge(a[:, :64], left_only[:, :64], TOLERANCE, ALLOW)
    r_right, _ = judge(a[:, 64:], left_only[:, 64:], TOLERANCE, ALLOW)
    check("side by side: only the left eye differs", not r_left["equal"] and r_right["equal"])
    print("%d checks, %d failed" % (checks, failed))
    return 1 if failed else 0


def main(argv):
    if "--selftest" in argv:
        return selftest()
    names = [x for i, x in enumerate(argv[1:], 1) if not x.startswith("--") and argv[i - 1] not in ("--tolerance", "--allow", "--heat")]
    if len(names) != 2:
        print(__doc__)
        return 2
    num = lambda flag, default: float(argv[argv.index(flag) + 1]) if flag in argv else default
    heat = argv[argv.index("--heat") + 1] if "--heat" in argv else None
    return compare(names[0], names[1], "--sbs" in argv, num("--tolerance", TOLERANCE), num("--allow", ALLOW), heat)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
