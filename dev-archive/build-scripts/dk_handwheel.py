"""dk_handwheel.py -- the wheel opens round the hand and faces the eyes, whichever way he has turned (DRK-086, 071, 074)
(2026-12-28, port b139; pretend headset, a level, VR Bench on). About a minute and a half.

    python dk_handwheel.py [folder for two pictures]

For the head straight ahead and turned 100 degrees in the room (so that the body turns after it and the room is turned back):
  1  B held: the wheel's middle is the right hand, it faces the eyes; the hand moved toward each slice lights that one; back
     in the middle nothing is lit, and let go there nothing changes
  2  Y held: the same round the left hand
  3  a gun is picked and comes into the hand
  4  wheel.at_hand 0 (as before): the wheel hangs in front of where the head really looks
PASS / FAIL per line, FAILS=n at the end; head, controllers and wheel.at_hand are put back."""
import json
import math
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_kick as K  # noqa: E402
import dk_wheel as W  # noqa: E402
import vb_input as I  # noqa: E402
import vb_settings as S  # noqa: E402

SIM = os.path.expandvars(r"%LOCALAPPDATA%\OpenXR-Simulator\head_pose_command.json")
HEAD = (0.0, 1.7, 0.0)
RIGHT, LEFT = (0.18, 1.35, -0.38), (-0.20, 1.30, -0.35)     # as seen by a head that looks straight ahead
TURN = 100.0                     # degrees left: over the 70 he waits standing still
SETTLE_TURN_S = 6.0
OPEN_S, STEP_S = 0.5, 0.25
TOL_M, TOL_DEG = 0.004, 1.0
g_fails = 0
g_yaw = 0.0


def check(ok, what):
    global g_fails
    g_fails += 0 if ok else 1
    print("    %s %s" % ("PASS" if ok else "FAIL", what), flush=True)
    return ok


def head(yaw_deg):
    global g_yaw
    g_yaw = yaw_deg
    json.dump({"x": HEAD[0], "y": HEAD[1], "z": HEAD[2], "yaw": math.radians(yaw_deg), "pitch": 0.0, "roll": 0.0}, open(SIM, "w"))


def round_(p):
    """a place seen from the straight-ahead head, for the head as it is turned now (yaw + = left)"""
    a = math.radians(g_yaw)
    x, z = p[0] - HEAD[0], p[2] - HEAD[2]
    return (HEAD[0] + x * math.cos(a) + z * math.sin(a), p[1], HEAD[2] - x * math.sin(a) + z * math.cos(a))


def hands(secs, r=RIGHT, l=LEFT, **buttons):
    W.put(secs, round_(r), round_(l), g_yaw, 0.0, buttons)


def wheel():
    t = K.vals("wheel.at", "wheel.open", "wheel.lit")
    v = [float(x) for x in re.findall(r"-?\d+\.\d+|-?\d+(?=\s|;| )", t["wheel.at"])]
    return {"c": v[0:3], "n": v[3:6], "u": v[6:9], "half": v[9], "hand": int(v[10]), "xy": v[11:13], "turned": v[13], "open": int(t["wheel.open"]), "lit": int(t["wheel.lit"])}


def slices():
    m = re.search(r"opened, (\d+) slices", K.vals("wheel.text")["wheel.text"])
    return int(m.group(1)) if m else 0


def one(which):
    """B or Y held: where it stands, and every slice"""
    left = which == "Y"
    at, key = (LEFT if left else RIGHT), ({"l_y": True} if left else {"b": True})
    hands(0.4)
    hands(OPEN_S, **key)
    w, n = wheel(), slices()
    want = round_(at)
    if not check(w["open"] == (2 if left else 0) and w["hand"] == (0 if left else 1), "%s held: the wheel is open round the %s hand, %d slices" % (which, "left" if left else "right", n)):
        hands(0.4)
        return n
    off = math.dist(w["c"], want)
    d = [HEAD[i] - want[i] for i in range(3)]
    x = [d[1] * w["n"][2] - d[2] * w["n"][1], d[2] * w["n"][0] - d[0] * w["n"][2], d[0] * w["n"][1] - d[1] * w["n"][0]]
    ang = math.degrees(math.atan2(math.hypot(*x), sum(a * b for a, b in zip(d, w["n"]))))    # not acos: three printed decimals read as 1.8 degrees there
    check(off < TOL_M and ang < TOL_DEG, "its middle is %.1f mm off the hand, it faces the eyes to %.2f degrees (the room turned back by %.0f)" % (1000 * off, ang, w["turned"]))
    good = []
    for k in range(n):
        spot = W.moved(at, k, n)          # worked out for the straight head; round_ turns it with him
        hands(STEP_S, **{("l" if left else "r"): spot}, **key)
        good.append(wheel()["lit"] == k)
    check(all(good) and n > 0, "the hand moved toward each slice lights it: %d of %d" % (sum(good), n))
    hands(STEP_S, **key)
    check(wheel()["lit"] == -1, "back in the middle: nothing lit")
    before = K.vals("wheel.picks", "wheel.cancels")
    hands(0.5)
    now = K.vals("wheel.picks", "wheel.cancels")
    check(now["wheel.picks"] == before["wheel.picks"] and now["wheel.cancels"] != before["wheel.cancels"], "let go there: nothing picked")
    return n


def pick(n):
    """a slice other than the gun in hand"""
    for k in range(n):
        hands(0.3)
        hands(OPEN_S, b=True)
        hands(STEP_S, r=W.moved(RIGHT, k, n), b=True)
        hands(1.2)
        t = K.vals("wheel.text")["wheel.text"]
        if "asked the game" in t:
            return check(True, "picked: %s" % t)
    return check(False, "no slice asked for another gun: %s" % t)


def before_way():
    K.put("wheel.at_hand", 0)
    hands(0.3)
    hands(OPEN_S, b=True)
    w = wheel()
    a = math.radians(g_yaw)
    want = (HEAD[0] - 0.45 * math.sin(a), HEAD[1], HEAD[2] - 0.45 * math.cos(a))
    check(math.dist(w["c"], want) < 0.02, "at_hand 0: %.1f cm off the place in front of where the head looks" % (100 * math.dist(w["c"], want)))
    hands(0.4)
    K.put("wheel.at_hand", 1)


def picture(folder, name):
    import dk_own  # noqa: F401
    import vb_sim
    hands(OPEN_S, b=True)
    n = slices()
    import threading
    t = threading.Thread(target=lambda: hands(3.5, r=W.moved(RIGHT, 1, n), b=True))
    t.start()
    time.sleep(0.8)
    os.makedirs(folder, exist_ok=True)
    vb_sim.screenshot(os.path.join(folder, name), 2.0)
    t.join()
    hands(0.4)


def main(argv):
    if not K.in_level(60):
        sys.exit("not in a level")
    try:
        for yaw in (0.0, TURN):
            print("the head %s" % ("straight ahead" if yaw == 0 else "turned %.0f degrees left in the room" % yaw), flush=True)
            head(yaw)
            hands(1.0 if yaw == 0 else SETTLE_TURN_S)
            n = one("B")
            one("Y")
            if yaw:
                check(abs(K.num("body.turned")) > 60, "(the body did turn after it: %.0f)" % K.num("body.turned"))
            pick(n)
            before_way()
            if argv:
                picture(argv[0], "wheel-%.0f.png" % yaw)
    finally:
        head(0.0)
        K.say("wheel.at_hand", 1)
        K.hang_up()
        time.sleep(0.5)
        I.write(I.Input().clear())
    print("FAILS=%d" % g_fails, flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
