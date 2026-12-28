"""dk_dot.py -- the red dot on the barrel and the darkling orders toward it (DRK-076, port b131).

    python dk_dot.py <build folder> [g15] [--pics <folder outside every repo>]      about 60 s

In a level on the pretend headset (dk_place.py ... --keep). The dot is drawn by the game; the port hands its line trace the
barrel's direction and keeps where it ended (dot.x/y/z).
  1  the control, dot.gun 0: the port puts no dot
  2  dot.gun 1: every picture has one, and its line is the last shot's barrel to half a degree (dot.shot_off)
  3  the hand turned 30 degrees aside and up: the dot's place turns by as much, seen from the muzzle
  4  the recoil: with dot.still the dot does not move during a shot, without it it does
  5  an order pressed (needs a level where the Darkness can be used; else said so)
Everything is put back at the end."""
import math
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_kick as K  # noqa: E402
import dk_moves as M  # noqa: E402
import dk_shoot as G  # noqa: E402
import dk_solids as W  # noqa: E402

SETTLE_S = 0.8
SHOT_TOL_DEG = 0.6        # dk_kick's: the barrel's own sway between two rounds
TURN_TOL_DEG = 2.5
BODY_TOL_DEG = 1.0
STILL_S = 0.5


def three(a):
    v = K.vals(*("%s%s" % (a, c) for c in "xyz"))
    return [float(v["%s%s" % (a, c)]) for c in "xyz"]


def right_hand():
    t = K.vals("ik.last")["ik.last"]
    return [float(v) for v in re.search(r"(?:^| )R\(([-\d. ]+)\)", t).group(1).split()]


def angles(a, b):
    """yaw, pitch of the way a -> b, degrees"""
    d = [y - x for x, y in zip(a, b)]
    return math.degrees(math.atan2(d[1], d[0])), math.degrees(math.atan2(d[2], math.hypot(d[0], d[1])))


def wrap(a):
    return (a + 180.0) % 360.0 - 180.0


def main(argv):
    if not argv:
        sys.exit(__doc__)
    what = next((a for a in argv[1:] if re.fullmatch(r"g\d+", a)), "g15")
    pics = argv[argv.index("--pics") + 1] if "--pics" in argv else None
    W.head()
    G.hold(0.0, 0.0, 0.0)
    if not K.in_level():
        sys.exit("no level on the headset yet: nothing run")
    want = K.A.IS_TABLE.get(int(what[1:]))
    if not K.A.take_right_one(want):
        K.A.T.bring(what)
        K.A.take_right_one(want)
    M.check(K.refill(what), "the gun has rounds")
    was = {k: K.num(k) for k in ("dot.gun", "dot.still")}

    def aim(yaw, pitch):
        G.hold(yaw, pitch, 0.0)
        time.sleep(SETTLE_S)

    def shot(name):
        if pics:
            from dk_colour import vb_sim
            vb_sim.screenshot(os.path.join(pics, "dot-%s.png" % name), 1.0)

    try:
        up = math.pi / 3                                 # level with the horizon: the test's own 0 / 0 points steeply down
        aim(0.0, up)
        print("1  the control: the game's own dot")
        K.put("dot.gun", 0)
        time.sleep(0.4)
        n = K.num("dot.set")
        time.sleep(0.5)
        M.check(K.num("dot.set") == n, "switched off the port puts none")
        shot("off")
        print("2  on the barrel")
        K.put("dot.gun", 1)
        time.sleep(0.4)
        a = K.vals("dot.set", "dot.hits", "dot.others", "ik.drawn_calls")
        time.sleep(1.0)
        b = K.vals("dot.set", "dot.hits", "dot.others", "dot.off", "dot.dist")
        M.check(int(b["dot.set"]) - int(a["dot.set"]) > 20, "%d dots in a second, %d met something, %d of anybody else's; the game's own line was %s degrees off; %s units away" % (
            int(b["dot.set"]) - int(a["dot.set"]), int(b["dot.hits"]) - int(a["dot.hits"]), int(b["dot.others"]) - int(a["dot.others"]), b["dot.off"], b["dot.dist"]))
        shot("on")
        for word, y, p in (("ahead", 0.0, up), ("30 right", 0.52, up), ("20 up", 0.0, up + 0.35)):
            aim(y, p)
            K.tap()
            time.sleep(1.0)
            off = K.num("dot.shot_off")
            M.check(0.0 <= off < SHOT_TOL_DEG, "%s: the shot left %.2f degrees off the dot's line" % (word, off))
        print("3  the dot turns with the hand")
        aim(0.0, up)
        base = angles(right_hand(), three("dot."))
        for word, y, p in (("30 right", 0.5236, up), ("30 left", -0.5236, up), ("15 up", 0.0, up + 0.2618)):
            aim(y, p)
            now = angles(right_hand(), three("dot."))
            shot(word.replace(" ", "-"))
            dy, dp = wrap(now[0] - base[0]), now[1] - base[1]
            wy, wp = (30.0 if y else 0.0), (15.0 if p > up else 0.0)
            M.check(abs(abs(dy) - wy) < TURN_TOL_DEG and abs(dp - wp) < TURN_TOL_DEG, "%s: the dot went %+.1f aside, %+.1f up" % (word, dy, dp))
        print("4  the recoil")
        aim(0.0, up)
        for still in (1, 0):
            K.put("dot.still", still)
            time.sleep(0.3)
            r, at0 = right_hand(), three("dot.")
            K.tap()
            most, end = 0.0, time.time() + STILL_S
            while time.time() < end:
                now = angles(r, three("dot."))
                a0 = angles(r, at0)
                most = max(most, math.hypot(wrap(now[0] - a0[0]), now[1] - a0[1]))
            print("     dot.still %d: the dot moved at most %.2f degrees during the shot" % (still, most))
            if still:
                M.check(most < 1.0, "it stays on the aim")
            time.sleep(0.8)
        v = K.vals("point.ordered", "point.armed", "point.holed", "point.stale", "point.off")
        print("5  orders so far:", v)
    except Exception:
        M.g_fail += 1
        raise
    finally:
        for k, x in was.items():
            K.put(k, x)
        K.hang_up()
        G.main(["pass"])
        print("FAILS=%d" % M.g_fail)
    return M.g_fail


if __name__ == "__main__":
    sys.exit(1 if main(sys.argv[1:]) else 0)
