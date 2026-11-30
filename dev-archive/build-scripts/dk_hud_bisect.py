"""dk_hud_bisect.py -- find the draw kind of the game's 2D layer (captions, HUD) by halving (DRK-020, 2026-11-30).

    python dk_hud_bisect.py [wait seconds]

Needs a running test build with SDK patch 18 and vr_hud_draws.cpp (port b057 on) in a level where a caption will show
(NY3_Mansion: "the sun shall fall into darkness" about 90 s after the boat film). Switches hudd.probe on, then watches
the bridge's picture (left eye, quarter size) for caption text: neutral near-white pixels in the band where captions
sit. Once there is enough, it halves the draw kinds hudd.row .. hudd.row_end (test 3) by halves: a range whose halving
makes the caption's white drop below DROP_SHARE of the baseline holds the caption's kind. It prints the row found and
logs it with hudd.dump ([HUDDRAW] lines in the game's log); the test is switched off at the end. Tefa's screenshots of
2026-11-30 put the HUD's icons in the same 2D layer as the captions (beside them, bottom corners).
"""
import os, sys, time

import numpy as np

sys.path.insert(0, os.path.expanduser("~/github-backups/mcp-game-bridge-cubed/server"))
import bridge_client as B

SHOT_SCALE = "0.25"
BAND_Y = (0.74, 0.92)        # the caption's band, share of the eye's height (Tefa's screenshot: about 0.83)
BAND_X = (0.15, 0.85)
WHITE_MIN = 225              # every channel above this ...
NEUTRAL_MAX = 14             # ... and within this of each other (the sand is yellow, the text white)
CAPTION_MIN = 120            # this many such pixels = a caption is up
DROP_SHARE = 0.4             # halving the caption's kind leaves less than this share of its white in the band
SETTLE_S = 0.25              # after a change, let a few frames go by
WAIT_DEFAULT_S = 240


def white(b):
    r = b.request("shot " + SHOT_SCALE)
    if not r.blobs:
        return 0
    data, meta = r.blobs[0]
    w, h, st = int(meta["w"]), int(meta["h"]), int(meta.get("stride", int(meta["w"]) * 4))
    a = np.frombuffer(data, dtype=np.uint8).reshape(h, st // 4, 4)[:, : w // 2, :3].astype(np.int16)   # left eye
    eh, ew = a.shape[0], a.shape[1]
    band = a[int(eh * BAND_Y[0]):int(eh * BAND_Y[1]), int(ew * BAND_X[0]):int(ew * BAND_X[1])]
    lo, hi = band.min(axis=2), band.max(axis=2)
    return int(((lo > WHITE_MIN) & (hi - lo < NEUTRAL_MAX)).sum())


def setv(b, name, value):
    b.request("set %s %s" % (name, value))


def main(argv):
    wait_s = float(argv[0]) if argv else WAIT_DEFAULT_S
    b = B.Bridge(B.resolve("darknessrecomp.exe"))
    setv(b, "hudd.probe", 1)
    setv(b, "hudd.test", 0)
    end = time.time() + wait_s
    while time.time() < end:
        base = white(b)
        if base >= CAPTION_MIN:
            break
    else:
        print("no caption seen in", wait_s, "s")
        return
    n = int(b.request("get hudd.rows").lines[0].split("=")[1])
    print(time.strftime("%H:%M:%S"), "caption up: white", base, "| draw kinds", n, flush=True)
    lo, hi = 0, n
    while hi - lo > 1:
        mid = (lo + hi) // 2
        setv(b, "hudd.row", lo)
        setv(b, "hudd.row_end", mid)
        setv(b, "hudd.test", 3)
        time.sleep(SETTLE_S)
        halved = white(b)
        setv(b, "hudd.test", 0)
        time.sleep(SETTLE_S)
        again = white(b)
        print("rows %d-%d halved: white %d (then %d unhalved)" % (lo, mid - 1, halved, again), flush=True)
        if again < CAPTION_MIN:
            print("the caption went away during the search; stopped at rows", lo, "-", hi - 1)
            break
        if halved < DROP_SHARE * again:
            hi = mid
        else:
            lo = mid
    setv(b, "hudd.test", 0)
    print("caption draw kind: row", lo if hi - lo == 1 else "%d-%d" % (lo, hi - 1), flush=True)
    b.request("hudd.dump")


if __name__ == "__main__":
    main(sys.argv[1:])
