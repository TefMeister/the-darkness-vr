"""dk_hud_bisect.py -- find the draw kind of the game's 2D layer (captions, HUD) by halving (DRK-020, 2026-11-30).

    python dk_hud_bisect.py [wait seconds] [--lo N --hi M]

Needs a running test build with SDK patch 18 and vr_hud_draws.cpp (port b057 on) in a level where captions will show
(NY3_Mansion: two captions at the darkening, about 90 s after the boat film), the pretend head and hands held still.

How it tells the caption apart (v2, 2026-11-30: v1 counted the bright sand as caption white): a REFERENCE picture of
the band where captions sit is taken at the start, before any caption. Caption pixels C = near-white now and not
near-white in the reference. A caption is up while C is big enough. To test a range of draw kinds it halves them
(hudd.test 3) and asks: are the C pixels still white? A caption that was not halved is still drawn on top at the same
place, whatever happened to the world behind it; a halved caption has moved toward the middle. Ranges are halved
until one kind is left; if a caption fades mid-search the search waits for the next one and goes on from where it was.
At the end: the row found, hudd.dump ([HUDDRAW] lines in the game's log), the test off.
"""
import os, sys, time

import numpy as np

sys.path.insert(0, os.path.expanduser("~/github-backups/mcp-game-bridge-cubed/server"))
import bridge_client as B

SHOT_SCALE = "0.25"
BAND_Y = (0.72, 0.94)        # the caption's band, share of the eye's height (Tefa's screenshot: about 0.83)
BAND_X = (0.10, 0.90)
WHITE_MIN = 215              # a pixel is near-white when every channel is above this
CAPTION_MIN = 150            # this many new near-white pixels = a caption is up
STILL_SHARE = 0.5            # under this share of C still white = the caption moved (its kind was halved)
GONE_SHARE = 0.6             # unhalved, under this share of C still white = the caption has faded
SETTLE_S = 0.12              # after a change, let a few frames go by
WAIT_DEFAULT_S = 300


def band(b):
    r = b.request("shot " + SHOT_SCALE)
    if not r.blobs:
        return None
    data, meta = r.blobs[0]
    w, h, st = int(meta["w"]), int(meta["h"]), int(meta.get("stride", int(meta["w"]) * 4))
    a = np.frombuffer(data, dtype=np.uint8).reshape(h, st // 4, 4)[:, : w // 2, :3]   # left eye
    eh, ew = a.shape[0], a.shape[1]
    return a[int(eh * BAND_Y[0]):int(eh * BAND_Y[1]), int(ew * BAND_X[0]):int(ew * BAND_X[1])].min(axis=2) > WHITE_MIN


def setv(b, name, value):
    b.request("set %s %s" % (name, value))


def wait_caption(b, ref, end):
    while time.time() < end:
        now = band(b)
        if now is None:
            continue
        c = now & ~ref
        if int(c.sum()) >= CAPTION_MIN:
            return c
    return None


def main(argv):
    wait_s = float(argv[0]) if argv and not argv[0].startswith("--") else WAIT_DEFAULT_S
    b = B.Bridge(B.resolve("darknessrecomp.exe"))
    setv(b, "hudd.probe", 1)
    setv(b, "hudd.test", 0)
    time.sleep(SETTLE_S)
    ref = band(b)
    print(time.strftime("%H:%M:%S"), "reference taken: %d near-white pixels in the band" % int(ref.sum()), flush=True)
    end = time.time() + wait_s
    lo = int(argv[argv.index("--lo") + 1]) if "--lo" in argv else None
    hi = int(argv[argv.index("--hi") + 1]) if "--hi" in argv else None
    while time.time() < end:
        c = wait_caption(b, ref, end)
        if c is None:
            break
        if lo is None:
            lo, hi = 0, int(b.request("get hudd.rows").lines[0].split("=")[1])
        print(time.strftime("%H:%M:%S"), "caption up: %d caption pixels | searching rows %d-%d" % (int(c.sum()), lo, hi - 1), flush=True)
        n = max(1, int(c.sum()))
        while hi - lo > 1:
            mid = (lo + hi) // 2
            setv(b, "hudd.row", lo)
            setv(b, "hudd.row_end", mid)
            setv(b, "hudd.test", 3)
            time.sleep(SETTLE_S)
            halved = band(b)
            setv(b, "hudd.test", 0)
            time.sleep(SETTLE_S)
            again = band(b)
            sh = float((halved & c).sum()) / n
            su = float((again & c).sum()) / n
            print("  rows %d-%d halved: %.2f of the caption still there (%.2f unhalved)" % (lo, mid - 1, sh, su), flush=True)
            if su < GONE_SHARE:
                print("  the caption faded; waiting for the next one", flush=True)
                break
            if sh < STILL_SHARE:
                hi = mid
            else:
                lo = mid
        if hi - lo <= 1:
            break
    setv(b, "hudd.test", 0)
    print("caption draw kind:", ("row %d" % lo) if (lo is not None and hi - lo == 1) else "not settled (rows %s-%s)" % (lo, None if hi is None else hi - 1), flush=True)
    b.request("hudd.dump")


if __name__ == "__main__":
    main(sys.argv[1:])
