"""dk_flash.py -- the muzzle flash held still, and its size (DRK-080, port b128): counted in pictures, not in counters.

    python dk_flash.py <build folder> [g15 | g4 | g3 ...] [--pics <folder outside every repo>]      about 40 s

The game must be in a level on the pretend headset with VR Bench on (dk_place.py ... --keep). One shot is held (the app's
FIRE) on frame after frame until the bright burst stands, then its size is set to 1, 0.5, 0.2 and 0 with nothing else moving.
What is measured: the points round the gun that are clearly brighter than in the same picture at size 0, taken right after it. (The first
version counted near-white points against one picture of the start: the level's opening daylight fades, and that was all it saw.)
  1  the burst stands on a held frame, and still stands 3 s later
  2  its near-white area falls with flash.size, step by step
  3  size 0 = none left; the game's own size is there again after
  4  the sparks, a layer drawn elsewhere, alone (b130)
The port's size is put back at the end."""
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import numpy as np  # noqa: E402
from PIL import Image  # noqa: E402
import dk_kick as K  # noqa: E402
import dk_moves as M  # noqa: E402
import dk_moves_all as A  # noqa: E402
import dk_shoot as G  # noqa: E402
from dk_colour import vb_sim  # noqa: E402

# the pistol hangs down before him; a long gun is held level (its muzzle would be under the picture)
LONG = ("g1", "g2", "g3", "g5", "g18")
LEVEL_DEG, LEVEL_DOWN_M = 85.0, 0.25
LOOK_AT = (0.0, 0.6, 1.0, 1.5, 2.0, 3.0, 5.0, 8.0)     # frames; the flash's own first frame is 0 (b129)
GONE_AT = 40.0              # a frame with no flash left
CROP = (0.50, 0.40, 1.00, 1.00)     # left, top, right, bottom of the picture: the right hand, held low
SETTLE_S = 0.45
BRIGHTER = 40               # of 255: clearly brighter than without the flash
LEAST = 300                 # points: a burst
SIZES = (1.0, 0.5, 0.2, 0.0)


def main(argv):
    folder = os.path.join(os.path.abspath(argv[0]), "reframework", "data", "grip_zones")
    what = next((a for a in argv[1:] if re.fullmatch(r"g\d+", a)), "g15")
    pics = argv[argv.index("--pics") + 1] if "--pics" in argv else os.environ["TEMP"]
    want = A.IS_TABLE[int(what[1:])]
    if not A.take_right_one(want):
        A.T.bring(what)
        A.take_right_one(want)
    if what in LONG:
        K.HAND_PITCH[0] = LEVEL_DEG
        G.DOWN[0] = LEVEL_DOWN_M
    G.hold(0.0, K.HAND_PITCH[0], 0.0)
    time.sleep(1.5)
    M.check(K.refill(what), "the gun has rounds")
    app = M.App(folder)
    was = K.num("flash.size")

    def grey(name):
        p = os.path.join(pics, "flash-%s-%s.png" % (what, name))
        vb_sim.screenshot(p, 1.0)
        im = Image.open(p).convert("L")
        w, h = im.size
        return np.asarray(im.crop((int(w * CROP[0]), int(h * CROP[1]), int(w * CROP[2]), int(h * CROP[3]))), dtype=int)

    def burst(name, size=1.0):
        """points round the gun brighter than the same moment without a flash"""
        K.put("flash.size", size)
        time.sleep(SETTLE_S)
        lit = grey(name)
        K.put("flash.size", 0.0)
        time.sleep(SETTLE_S)
        return int((lit - grey(name + "-without") > BRIGHTER).sum())

    try:
        K.put("flash.size", 1.0)
        for _ in range(2):                              # ordinary shots: how far the flash is ahead of the port's clock
            K.tap()
            time.sleep(1.0)
        v = K.vals("kick.flash_gap", "kick.flash_lead", "flash.noted")
        print("     the burst began %s frames after the shot's own time; it is %s frames ahead of the port's clock; %s effects known"
              % (v["kick.flash_gap"], v["kick.flash_lead"], v["flash.noted"]))
        app.say(fire=True, fire_seq=time.time() % 1e6, fire_frame=0.0, fire_slow=0.0)
        time.sleep(0.6)
        K.tap()
        time.sleep(0.5)
        M.check(int(K.num("kick.state")) == 2, "a shot is held")
        seen = []
        for f in LOOK_AT:
            app.say(fire_frame=f)
            seen.append((burst("f%.1f" % f), f))
        print("     the burst's points by frame: " + ", ".join("%.1f: %d" % (f, n) for n, f in seen))
        most, at = max(seen)
        M.check(most > LEAST, "the bright burst stands on frame %.1f (%d points)" % (at, most))
        app.say(fire_frame=at)
        time.sleep(2.0)
        n0, others = K.num("flash.sized"), K.num("flash.others")
        got = [burst("size%.1f" % x, x) for x in SIZES]
        M.check(got[0] > 0.7 * most, "... and still stands seconds later (%d)" % got[0])
        print("     points by size: " + ", ".join("%.1f: %d" % x for x in zip(SIZES, got)))
        print("     layers sized %d, somebody else's %d, nobody's %d, the last one's life %.2f s"
              % (K.num("flash.sized") - n0, K.num("flash.others") - others, K.num("flash.nobody"), K.num("flash.life")))
        M.check(got[0] > got[1] > got[2] and got[1] < 0.6 * got[0] and got[2] < 0.25 * got[0], "the burst shrinks with its size")
        M.check(got[3] < 0.03 * got[0] + 30, "size 0: gone (what moves by itself between two pictures: %d)" % got[3])
        M.check(burst("back") > 0.7 * got[0], "size 1: the game's own again")
        # the sparks alone (b130): everything else at size 0
        K.put("flash.size", 0.0)
        n0, out0 = K.num("flash.sparks_sized"), K.num("flash.sparks_out")
        pics_of = {}
        for x in (1.0, 0.5, 0.2, 0.0):
            K.put("flash.sparks", x)
            time.sleep(SETTLE_S)
            pics_of[x] = grey("sparks%.1f" % x)
        got = [int((pics_of[x] - pics_of[0.0] > BRIGHTER).sum()) for x in (1.0, 0.5, 0.2)]
        print("     the sparks' points at 1 / 0.5 / 0.2 against none: %d / %d / %d; drawn sized %d, left out %d, others %d"
              % (*got, K.num("flash.sparks_sized") - n0, K.num("flash.sparks_out") - out0, K.num("flash.sparks_others")))
        if what in ("g1", "g2"):
            print("     a shotgun: no spark layer of its own (0 on the combat shotgun, 2026-12-28)")
        else:
            M.check(K.num("flash.sparks_sized") > n0 and K.num("flash.sparks_out") > out0, "the player's spark layers are known")
        M.check(got[0] < 60 or got[0] > got[1] > got[2], "the sparks shrink with their size (or there are none on this frame)")
        K.put("flash.sparks", -1.0)
        time.sleep(SETTLE_S)
        left = grey("size0-held")
        app.say(fire_frame=GONE_AT)
        time.sleep(SETTLE_S)
        print("     bright at any size and not touched by it (smoke, the kicked gun): %d points" % int((left - grey("gone") > BRIGHTER).sum()))
    finally:
        app.say(fire=False)
        time.sleep(0.5)
        app.stop()
        if os.path.exists(app.path):
            os.remove(app.path)
        K.put("flash.size", was)
        K.put("flash.sparks", -1.0)
        K.hang_up()
        G.main(["pass"])
    print("FAILS=%d" % M.g_fail)
    return 1 if M.g_fail else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
