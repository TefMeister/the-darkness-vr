"""dk_lean_body.py -- does Jackie's drawn body go along with the lean, and do his feet stay on the floor? (DRK-095, port b134)

    python dk_lean_body.py [picture prefix]      about 60 s; in a level on the pretend headset (dk_place.py ... --keep)

  1  the head still, the body alone moved 10 units down by the test number: pelvis and feet go down 10, the view and the hands do not
  2  the same with the knees bending: the pelvis goes down, the feet stay
  3  ten seconds of it: nothing piles up
  4  real leans: the pelvis goes along by as much as the view; from 38 cm down on the feet sink for the rest
  5  off again: he stands as he stood
Every number is put back at the end. With a prefix a picture of the picture-worthy ones is kept."""
import json
import math
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_kick as K  # noqa: E402
import dk_lean as L  # noqa: E402
import dk_moves as M  # noqa: E402
import dk_shoot as G  # noqa: E402
import dk_solids as W  # noqa: E402

UNITS_M = 39.37
TEST_U = 10.0
LEGS_MOST_U = 15.0
TOL_U = 0.35             # he breathes
HAND_U = 0.05
HANDS_DOWN_M = 0.30      # the pretend hands under the eyes
LOOK_DOWN = -60.0        # the simulator's own number
KEYS = ("lean.on", "lean.body", "lean.legs", "lean.body_test")


def body(n=12):
    """the middle of some looks (his chest and hips breathe): pelvis, foot, hands' distance from the controllers"""
    rows = []
    for _ in range(n):
        v = K.vals("lean.pelvis_z", "lean.foot_z", "lean.foot_off", "limbs.grip_off_right", "limbs.grip_off_left")
        rows.append([float(v.get(k, "nan")) for k in ("lean.pelvis_z", "lean.foot_z", "lean.foot_off", "limbs.grip_off_right", "limbs.grip_off_left")])
        time.sleep(0.05)
    return [sorted(r[i] for r in rows)[n // 2] for i in range(5)]


def main(argv):
    prefix = argv[0] if argv else ""
    if not K.in_level():
        sys.exit("no level on the headset yet: nothing run")

    def shot(name):
        if prefix:
            from dk_colour import vb_sim
            vb_sim.screenshot(prefix + name + ".png", 1.0)

    def hands(b, word):
        """an arm asked to reach past its own length cannot: only the others are judged"""
        v = K.vals("limbs.reach_right", "limbs.reach_left")
        reach = [float(v["limbs.reach_right"]), float(v["limbs.reach_left"])]
        bad = [i for i in (0, 1) if reach[i] < 0.98 and b[3 + i] > HAND_U]
        M.check(not bad, "%sthe hands are %.3f %.3f off the controllers, the arms reach %.2f %.2f of their length" % (word, b[3], b[4], *reach))

    was = {k: K.num(k) for k in KEYS}
    W.head()
    G.DOWN[0] = HANDS_DOWN_M
    G.hold(0.0, 60.0, 0.0)
    time.sleep(1.0)
    try:
        for k, v in (("lean.on", 0), ("lean.body", 1), ("lean.legs", 0), ("lean.body_test", -0.001)):   # the feet are only read while moved
            K.put(k, v)
        time.sleep(0.6)
        cam0, b0 = L.cam(), body()
        print("     standing: pelvis %.2f, foot %.2f, hands off %.3f %.3f; bones %s" % (b0[0], b0[1], b0[3], b0[4], K.vals("lean.bones")))

        print("1  the body alone, 10 down")
        K.put("lean.body_test", -TEST_U)
        time.sleep(0.5)
        b, c = body(), L.cam()
        M.check(abs(b[0] - b0[0] + TEST_U) < TOL_U and abs(b[1] - b0[1] + TEST_U) < TOL_U, "pelvis %+.2f, foot %+.2f" % (b[0] - b0[0], b[1] - b0[1]))
        M.check(math.dist(c, cam0) < 0.5, "the view moved %.2f units" % math.dist(c, cam0))
        hands(b, "")

        print("2  with the knees")
        K.put("lean.legs", 1)
        time.sleep(0.5)
        b = body()
        M.check(abs(b[0] - b0[0] + TEST_U) < TOL_U and abs(b[1] - b0[1]) < TOL_U, "pelvis %+.2f, foot %+.2f, %.3f off where it was wanted" % (b[0] - b0[0], b[1] - b0[1], b[2]))

        print("3  ten seconds of it")
        time.sleep(10.0)
        b2 = body()
        M.check(abs(b2[0] - b[0]) < TOL_U and abs(b2[1] - b[1]) < TOL_U, "pelvis %+.2f, foot %+.2f since" % (b2[0] - b[0], b2[1] - b[1]))
        K.put("lean.body_test", 0)

        print("4  real leans")
        K.put("lean.on", 1)
        for word, x, y, z, name in (("20 cm down", 0, -.2, 0, ""), ("35 cm down", 0, -.35, 0, ""), ("50 cm down", 0, -.5, 0, "down50"), ("15 cm aside, 10 down", .15, -.1, 0, "")):
            W.head(x, 1.7 + y, z)
            G.DOWN[0] = HANDS_DOWN_M - y       # the hands go along, as a person's do
            G.hold(0.0, 60.0, 0.0)
            time.sleep(0.6)
            b, down = body(), -y * UNITS_M
            sink = max(0.0, down - LEGS_MOST_U)
            M.check(abs(b[0] - b0[0] + down) < TOL_U and abs(b[1] - b0[1] + sink) < 2 * TOL_U, "%s: pelvis %+.2f (wanted %+.2f), foot %+.2f (wanted %+.2f), %.3f off" % (
                word, b[0] - b0[0], -down, b[1] - b0[1], -sink, b[2]))
            hands(b, "     ")
            if name:
                shot("on-" + name)
                K.put("lean.body", 0)
                time.sleep(0.4)
                v = K.vals("limbs.reach_right", "limbs.reach_left")
                print("     without the body's lean the arms are asked to reach %s %s, the hands %.3f %.3f off" % (v["limbs.reach_right"], v["limbs.reach_left"], *body()[3:]))
                shot("off-" + name)
                K.put("lean.body", 1)
        for name, y in (("upright", 0.0), ("ducked", -0.35)):      # a look down at himself
            json.dump({"x": 0.0, "y": 1.7 + y, "z": 0.0, "yaw": 0.0, "pitch": LOOK_DOWN, "roll": 0.0}, open(W.SIM, "w"))
            G.DOWN[0] = HANDS_DOWN_M - y
            G.hold(0.0, 60.0, 0.0)
            time.sleep(1.2)
            shot("legs-" + name)
        G.DOWN[0] = HANDS_DOWN_M
        G.hold(0.0, 60.0, 0.0)

        print("5  off again")
        W.head()
        K.put("lean.on", 0)
        K.put("lean.body_test", -0.001)
        time.sleep(0.6)
        b = body()
        M.check(abs(b[0] - b0[0]) < TOL_U and abs(b[1] - b0[1]) < TOL_U, "pelvis %+.2f, foot %+.2f from where they were" % (b[0] - b0[0], b[1] - b0[1]))
        print("     ", K.vals("lean.body_moved", "lean.legs_solved", "ik.drawn_calls", "ik.drawn_missed"))
    finally:
        for k, v in was.items():
            K.put(k, v)
        W.head()
        G.main(["pass"])
        print("FAILS=%d" % M.g_fail)
    return M.g_fail


if __name__ == "__main__":
    sys.exit(1 if main(sys.argv[1:]) else 0)
