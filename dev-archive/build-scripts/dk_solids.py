"""dk_solids.py -- the desk run for the app's Spheres tab on the port, build 3: THE BODY'S PARTS AND THE WORLD, which both
hands stop at (2026-12-28, DRK-039, port b123).

    python dk_solids.py <build folder>            about 50 s
    python dk_solids.py <build folder> --keep     leaves the world ball on, for the next start's check
    python dk_solids.py <build folder> again      after a new start: the kept world ball stands where it stood

The game must be in a level on the pretend headset with VR Bench on (dk_place.py ... --keep). It speaks the app's own words
with no app open: solids.json in the link's folder; it reads evp_state.json and the bridge (solids.*). PASS / FAIL per line:
  1  no file = no shapes, both hands where they were
  2  the fifteen parts, one small ball each, picked one after the other: every one is placed, the left ones on his left,
     head over neck over chest over stomach over hips over shins over feet, all within reach of the head
  3  the three sliders move the chest's ball right, up and to the front, by as much as they say
  4  THE PROOF: a ball of 6 cm on the world place the right hand is at, a little off its middle: the hand is moved out by what
     the sum says (ball + hand - distance), and touch.* / the drawn grip point agree; switched off = not moved (the control)
  5  the world ball stays put when the head turns and moves, and is written to solids_world.txt
The files as they were are put back (but with --keep). The controllers are freed at the end.
"""
import json
import math
import os
import random
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_kick as K  # noqa: E402
import dk_moves as M  # noqa: E402
import dk_shoot as G  # noqa: E402

U = 39.37                  # world units a metre
LEVEL = "ny3_mansion"      # where dk_place.py puts him
SETTLE_S = 0.5
PARTS = ["Head", "Neck_0", "Spine_2", "Spine_0", "Hip", "L_Shoulder", "R_Shoulder", "L_UpperArm", "R_UpperArm", "L_Thigh", "R_Thigh",
         "L_Shin", "R_Shin", "L_Foot", "R_Foot"]
HAND_R, BALL_R, OFF = 0.035, 0.06, 0.03
SIM = os.path.expandvars(r"%LOCALAPPDATA%\OpenXR-Simulator\head_pose_command.json")


def put(folder, shapes, sel=0):
    K.write(os.path.join(folder, "solids.json"), {"show": True, "sel": sel, "node": -1, "spheres": shapes})
    time.sleep(SETTLE_S)


def ball(on, r=0.01, **kw):
    return dict({"name": "dk test " + on, "on": on, "x": 0.0, "y": 0.0, "z": 0.0, "len": 0.0, "r": r, "yaw": 0.0, "pitch": 0.0}, **kw)


def three(*names):
    v = K.vals(*names)
    return [float(v[n]) for n in names]


def sel_world():
    return [c / U for c in three("solids.sel_x", "solids.sel_y", "solids.sel_z")]


def solids(folder):
    return M.state(folder).get("solids") or {}


def head(x=0.0, y=1.7, z=0.0, yaw=0.0):
    json.dump({"x": x, "y": y, "z": z, "yaw": yaw, "pitch": 0.0, "roll": 0.0}, open(SIM, "w"))
    time.sleep(1.0)


def world_ball(folder):
    """a ball made the app's way: at the right hand's place in the state file, moved OFF to its right so the hand is not in its
    dead middle. The port knows a kept ball by the four-decimal place it was made at, and the pretend hand is always at the
    same one: under a millimetre of its own makes this a new ball (without it the last run's was found, 2026-12-28)"""
    h = [c + random.uniform(-0.0009, 0.0009) for c in M.state(folder)["rhand_w"][:3]]
    return ball("world", BALL_R, x=OFF, wx=round(h[0], 4), wy=round(h[1], 4), wz=round(h[2], 4))


def again(folder):
    path = os.path.join(folder, "dk_solids_kept.json")
    was = json.load(open(path))
    end = time.time() + 40.0       # the level's opening move starts him more than 8 m away, where no world shape is placed
    while K.num("solids.sel_ok") != 1 and time.time() < end:
        time.sleep(1.0)
    now = sel_world()
    M.check(K.num("solids.sel_ok") == 1, "the kept world ball is placed after a new start")
    M.check(math.dist(now, was) < 0.002, "and stands where it stood: %.1f mm off" % (math.dist(now, was) * 1000))
    for f in ("solids.json", "solids_world.txt", "dk_solids_kept.json"):
        p = os.path.join(folder, f)
        if os.path.exists(p):
            os.remove(p)
    print("FAILS=%d" % M.g_fail)
    return M.g_fail


def main(argv):
    if not argv:
        sys.exit(__doc__)
    folder = os.path.join(os.path.abspath(argv[0]), "reframework", "data", "grip_zones")
    if "again" in argv:
        return again(folder)
    keep = "--keep" in argv
    names = ("solids.json", "solids_world.txt")
    kept = {n: open(os.path.join(folder, n), "rb").read() for n in names if os.path.exists(os.path.join(folder, n))}
    if "solids.json" in kept:
        os.remove(os.path.join(folder, "solids.json"))
    head()
    G.hold(0.0, 0.0, 0.0)
    time.sleep(1.5)
    if not K.in_level():
        sys.exit("no level on the headset yet (the hands are not placed): nothing run")
    try:
        level = K.vals("solids.level")["solids.level"]
        M.check(level == LEVEL, "the level's name: \"%s\"" % level)
        print("1  no file")
        s = solids(folder)
        M.check(s.get("n") == 0 and s.get("sel_ok") is False and s.get("push_mm") == [0.0, 0.0], "no shapes, nothing pushed (%s)" % json.dumps(s)[:140])

        print("2  the fifteen parts")
        at = {}
        for i, p in enumerate(PARTS):
            put(folder, [ball(q) for q in PARTS], i)
            s = solids(folder)
            if s.get("sel_ok"):
                at[p] = s["sel_at"]
        M.check(len(at) == 15 and s.get("n") == 15 and s.get("shapes") == 15, "every part is placed (%d of 15)" % len(at))
        cam = [0.0, 1.7, 0.0]
        for p in PARTS:
            if p in at:
                print("    %-11s right %+.2f  up %+.2f  front %+.2f m of the head" % (p, at[p][0] - cam[0], at[p][1] - cam[1], cam[2] - at[p][2]))
        M.check(all(at["L" + p][0] < at["R" + p][0] for p in ("_Shoulder", "_UpperArm", "_Thigh", "_Shin", "_Foot")), "the left ones are on his left")
        h = [at[p][1] for p in ("Head", "Neck_0", "Spine_2", "Spine_0", "Hip", "L_Shin", "L_Foot")]
        M.check(all(a > b for a, b in zip(h, h[1:])), "head, neck, chest, stomach, hips, shin, foot: each under the last")
        M.check(all(math.dist(at[p], cam) < 2.2 for p in at), "all of them within 2.2 m of the head")

        print("3  the sliders")
        put(folder, [ball("Spine_2")])
        base = solids(folder)["sel_at"]
        for key, axis, sign, word in (("x", 0, 1, "right"), ("y", 1, 1, "up"), ("z", 2, -1, "to the front")):
            put(folder, [ball("Spine_2", **{key: 0.2})])
            d = [a - b for a, b in zip(solids(folder)["sel_at"], base)]
            M.check(abs(math.hypot(*d) - 0.2) < 0.03 and sign * d[axis] > 0.14, "%s 20 cm goes %s: (%+.2f %+.2f %+.2f) in the room" % (key, word, *d))

        print("4  THE PROOF: the right hand and a ball in the world")
        os.remove(os.path.join(folder, "solids.json"))
        time.sleep(SETTLE_S)
        put(folder, [world_ball(folder)])
        s = solids(folder)
        M.check(s.get("n") == 1 and s.get("world_near") == 1 and s.get("sel_ok"), "one world ball, near (%s)" % K.vals("solids.text")["solids.text"])
        want = BALL_R + HAND_R - OFF
        push = K.num("solids.push_right")
        M.check(abs(push - want * 1000) < 3.0, "the hand is %.1f mm in and moved out by that; the sum says %.1f" % (push, want * 1000))
        M.check(s["push_mm"][0] == 0.0, "the left hand, 30 cm away, is not moved")
        grip_in = M.state(folder)["rhand_w"]
        K.put("solids.on", 0)
        time.sleep(0.4)
        M.check(K.num("solids.push_right") == 0 and K.num("solids.n") == 0, "THE CONTROL: switched off, nothing is placed or moved")
        K.put("solids.on", 1)
        time.sleep(0.4)
        M.check(abs(K.num("solids.push_right") - push) < 3.0, "on again: moved again")
        print("    the state's right hand:", [round(v, 3) for v in grip_in[:3]])

        print("5  the world ball stays where it is")
        was = sel_world()
        room = solids(folder)["sel_at"]
        head(0.25)                     # sideways only: the head's HEIGHT is not put into the game's camera yet, and a step
        #                                forward or back walks the player (measured 2026-12-28 with a fixed ball)
        now, room2 = sel_world(), solids(folder)["sel_at"]
        M.check(math.dist(was, now) < 0.002 and math.dist(room, room2) < 0.02,
                "the head 25 cm to the side: %.1f mm off in the world, %.1f cm in the room" % (math.dist(was, now) * 1000, math.dist(room, room2) * 100))
        head(0.0, 1.7, 0.0, 0.5)
        now, room2 = sel_world(), solids(folder)["sel_at"]
        M.check(math.dist(was, now) < 0.002, "the head turned 29 degrees: %.1f mm off in the world (%.1f cm in the room: the port walks him)" % (math.dist(was, now) * 1000, math.dist(room, room2) * 100))
        head()
        w = os.path.join(folder, "solids_world.txt")
        lines = open(w).read().splitlines() if os.path.exists(w) else []
        M.check(any(LEVEL in line for line in lines), "its place is kept in solids_world.txt, under this level's name (%s)" % (lines[-1:] or "nothing"))
        if keep:
            json.dump(sel_world(), open(os.path.join(folder, "dk_solids_kept.json"), "w"))
    except Exception:
        M.g_fail += 1                    # a run that fell over is not a pass
        raise
    finally:
        head()
        if not keep:
            for n in names:
                p = os.path.join(folder, n)
                if n in kept:
                    open(p, "wb").write(kept[n])
                elif os.path.exists(p):
                    os.remove(p)
        G.main(["pass"])
        print("FAILS=%d" % M.g_fail)
    return M.g_fail


if __name__ == "__main__":
    sys.exit(1 if main(sys.argv[1:]) else 0)
