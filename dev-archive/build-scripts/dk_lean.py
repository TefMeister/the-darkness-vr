"""dk_lean.py -- leaning and ducking: does the head's own movement in the room move the view, by as much? (DRK-095, port b129)

    python dk_lean.py <build folder> [g15]      about 70 s; in a level on the pretend headset (dk_place.py ... --keep)

THE PROOF is a ball that stays put in the world: when the view follows the head as it should, the ball stays at the same place
in the room too, wherever the head goes. Without leaning the whole world slides along with the head.
  1  the control, lean.on 0: the head 10 cm aside drags the ball along by 10 cm
  2  lean.on 1: right, left, forward, back, down, up and slantwise: the ball stays within 0.5 cm, the readouts say what the head did
  3  the head turned while leaning: the same
  4  the limits hold (2 m aside, down to the floor), and coming back he stands where he stood
  5  a shot fired at 25 cm of lean is still the player's: re-aimed (shot.set) and going where the gun points
  6  standing still and leaned he does not walk, and off again the view is where it was
lean.on, solids.json and the controllers are put back at the end."""
import json
import math
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_kick as K  # noqa: E402
import dk_moves as M  # noqa: E402
import dk_shoot as G  # noqa: E402
import dk_solids as W  # noqa: E402

TOL_CM = 0.5
WORLD_TOL_MM = 2.0
SIDE_CM, UP_CM, DOWN_CM = 30.0, 15.0, 60.0      # vr_lean_logic.h's limits
STAY_U = 1.0                                    # world units: he has not walked


def room_cm(folder):
    return [100.0 * v for v in W.solids(folder)["sel_at"]]


def cam():
    t = K.vals("ik.last")["ik.last"]
    return [float(v) for v in t[t.index("cam(") + 4:].split(")")[0].split()]


def lean():
    v = K.vals("lean.x", "lean.y", "lean.z")
    return [float(v[k]) for k in ("lean.x", "lean.y", "lean.z")]


def main(argv):
    if not argv:
        sys.exit(__doc__)
    folder = os.path.join(os.path.abspath(argv[0]), "reframework", "data", "grip_zones")
    path = os.path.join(folder, "solids.json")
    kept = open(path, "rb").read() if os.path.exists(path) else None
    if kept is not None:
        os.remove(path)
    W.head()
    G.hold(0.0, 0.0, 0.0)
    time.sleep(1.0)
    if not K.in_level():
        sys.exit("no level on the headset yet: nothing run")
    was_on = K.num("lean.on")
    what = next((a for a in argv[1:] if a[0] == "g" and a[1:].isdigit()), "g15")
    K.hang_up()                   # the helpers below have a bridge line of their own; it serves one caller
    if not K.A.take_right_one(K.A.IS_TABLE.get(int(what[1:]))):
        K.A.T.bring(what)
        K.A.take_right_one(K.A.IS_TABLE.get(int(what[1:])))
    G.hold(0.0, 0.0, 0.0)
    time.sleep(2.0)
    try:
        K.put("lean.on", 0)
        W.put(folder, [W.world_ball(folder)])
        M.check(W.solids(folder).get("sel_ok"), "a ball stands in the world")

        print("1  the control: leaning off")
        base = room_cm(folder)
        W.head(0.10)
        d = [a - b for a, b in zip(room_cm(folder), base)]
        M.check(abs(d[0] - 10.0) < 2.0, "the head 10 cm to the right drags the ball along: (%+.1f %+.1f %+.1f) cm" % tuple(d))
        W.head()
        time.sleep(1.5)               # the room step, on meanwhile, may still walk him back

        print("2  leaning on")
        K.put("lean.on", 1)
        time.sleep(0.5)
        world, base, cam0 = W.sel_world(), room_cm(folder), cam()
        print("     at rest: lean (%.2f %.2f %.2f) cm" % tuple(lean()))
        for word, x, y, z in (("10 cm right", .10, 0, 0), ("10 cm left", -.10, 0, 0), ("20 cm forward", 0, 0, -.20), ("15 cm back", 0, 0, .15),
                              ("40 cm down", 0, -.40, 0), ("8 cm up", 0, .08, 0), ("right, forward and down", .15, -.20, -.10)):
            W.head(x, 1.7 + y, z)
            d = [a - b for a, b in zip(room_cm(folder), base)]
            got, off = lean(), 1000 * math.dist(W.sel_world(), world)
            M.check(math.hypot(*d) < TOL_CM and off < WORLD_TOL_MM and math.dist(got, (100 * x, 100 * y, -100 * z)) < 0.3,
                    "%s: the ball is %.2f cm off in the room, %.1f mm in the world; lean (%.1f %.1f %.1f)" % (word, math.hypot(*d), off, *got))

        print("3  the head turned while leaning")
        W.head(0.15, 1.6, 0.0, 0.5)
        time.sleep(1.0)
        d = [a - b for a, b in zip(room_cm(folder), base)]
        M.check(math.hypot(*d) < TOL_CM, "15 cm right, 10 down, turned 29 degrees left: %.2f cm off in the room (%+.1f %+.1f %+.1f)" % (math.hypot(*d), *d))

        print("4  the limits")
        W.head(2.0, 1.7, 0.0)
        a = lean()
        W.head(0.0, 0.1, 0.0)
        b = lean()
        W.head(0.0, 2.5, 0.0)
        c = lean()
        M.check(SIDE_CM - 1 < a[0] <= SIDE_CM + 0.01 and -DOWN_CM - 0.01 <= b[1] < -DOWN_CM + 1 and UP_CM - 1 < c[1] <= UP_CM + 0.01,
                "2 m aside %.1f cm, to the floor %.1f, 80 cm up %.1f" % (a[0], b[1], c[1]))
        W.head()
        time.sleep(0.5)
        M.check(math.dist(cam(), cam0) < STAY_U, "back upright: the camera is %.2f units from where it was" % math.dist(cam(), cam0))

        print("5  a shot while leaning 25 cm")
        M.check(K.refill(what), "the gun has rounds")
        G.hold(0.0, 0.0, 0.0)
        shots = lambda: [int(K.vals(k).get(k, 0)) for k in ("shot.set", "shot.calls")]     # both are there from the first shot on
        for word, x in (("upright", 0.0), ("25 cm right", 0.25), ("25 cm left", -0.25)):
            W.head(x)
            n = shots()
            K.tap()
            time.sleep(1.0)
            m, v = shots(), K.vals("shot.final_off", "shot.barrel_off")
            M.check(m[0] > n[0], "%s: re-aimed %d of %d shots, %s degrees against the controller's up line (90 = straight), the barrel %s" % (
                word, m[0] - n[0], m[1] - n[1], v.get("shot.final_off"), v.get("shot.barrel_off")))

            if not m[1]:
                break
        print("6  leaned and still")
        W.head(0.25)
        c1 = cam()
        time.sleep(4.0)
        M.check(math.dist(cam(), c1) < STAY_U, "4 s at 25 cm: he moved %.2f units" % math.dist(cam(), c1))
        W.head()
        K.put("lean.on", 0)
        time.sleep(0.5)
        M.check(math.dist(cam(), cam0) < STAY_U, "off again: the view is %.2f units from where it was" % math.dist(cam(), cam0))
        v = K.vals("lean.moved", "lean.kept", "ik.drawn_missed", "ik.drawn_calls")
        print("     camera builds moved %s, the game's kept copy moved %s times, hand solves missed %s of %s" % (v["lean.moved"], v["lean.kept"], v["ik.drawn_missed"], v["ik.drawn_calls"]))
    except Exception:
        M.g_fail += 1
        raise
    finally:
        W.head()
        K.put("lean.on", was_on)
        if kept is not None:
            open(path, "wb").write(kept)
        elif os.path.exists(path):
            os.remove(path)
        G.main(["pass"])
        print("FAILS=%d" % M.g_fail)
    return M.g_fail


if __name__ == "__main__":
    sys.exit(1 if main(sys.argv[1:]) else 0)
