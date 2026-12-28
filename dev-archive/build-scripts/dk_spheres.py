"""dk_spheres.py -- the desk run for the app's Spheres tab on the port, build 1: hand spheres (2026-12-28, DRK-039).

    python dk_spheres.py <build folder> put [left|right] [shape 2] [r_m 0.03] [x_m 0.016]
    python dk_spheres.py <build folder> check
    python dk_spheres.py <build folder> clear

It speaks the app's own words with no app open: `put` writes handzones.json (one ball on that arm's shape, picked) into
the link's folder (reframework/data/grip_zones in the build folder), the way the app writes it (a new file moved over
the old one). `check` reads the port's answer after a second: the bridge's spheres.* values and the state file's
"handzones", and prints PASS / FAIL lines:
  - the tabs list holds "spheres";
  - after put: spheres.n 1, the arm's count 1, sel_ok, the state's sel_at within 25 cm of that hand's controller place
    (lhand_w / rhand_w: the ball rides the hand, so it has to be near it; a wrong room sum puts it metres away);
  - after clear: spheres.n 0, both arms 0, sel_ok false.
`clear` takes the file away (kept beside it as handzones.json.dk-test-off, never deleted).
The fingers' answer is read with dk_fingers.py: glide the right hand's fingers to the left index tip once with the
ball and once without; with it fingers.right's gap falls to 0 about 3 cm sooner and a `with` of 1000 is the ball.
The game must be up with both pretend hands shown (dk_evp_start.bat, or dk_place.py). Nothing here starts the game.
"""
import json
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.expanduser("~/github-backups/mcp-game-bridge-cubed/server"))

LINK = os.path.join("reframework", "data", "grip_zones")
FILE, OFF, STATE = "handzones.json", "handzones.json.dk-test-off", "evp_state.json"
SETTLE_S = 1.0            # the link's thread polls a few times a second; the state file is rewritten as often
RETRY_S = 0.05            # between two tries at a state file caught in the middle of a rewrite
BALL_R_M = 0.03           # put's ball when no size is given: 3 cm
BALL_ALONG_M = 0.016      # ... and its place along the bone: the middle of a 2 cm tip bone carried on by 0.8
NEAR_HAND_M = 0.25        # a hand sphere further than this from its hand's controller is a wrong room sum
NAMES = ["spheres.on", "spheres.n", "spheres.left", "spheres.right", "spheres.sel", "spheres.sel_ok", "spheres.reads", "spheres.bad", "spheres.text"]
g_fail = 0


def check(ok, what):
    global g_fail
    print("  %s %s" % ("PASS" if ok else "FAIL", what))
    g_fail += 0 if ok else 1


def bridge_read(names):
    import bridge_client as B
    b = B.Bridge(B.resolve("darknessrecomp.exe"))
    r = b.request("get " + " ".join(names))
    out = {}
    for line in str(getattr(r, "text", r)).splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            out[k.strip()] = v.strip().strip('"')
    return out


def state_read(folder):
    for _ in range(10):           # the port rewrites it in place: a read that meets the rewrite is tried again
        try:
            with open(os.path.join(folder, STATE), encoding="utf-8") as f:
                return json.load(f)
        except (OSError, ValueError):
            time.sleep(RETRY_S)
    return None


def put(folder, argv):
    arm = "R" if argv and argv[0].lower().startswith("r") else "L"
    rest = [a for a in argv if a.lower() not in ("left", "right")]
    shape = int(rest[0]) if len(rest) > 0 else 2
    r = float(rest[1]) if len(rest) > 1 else BALL_R_M
    x = float(rest[2]) if len(rest) > 2 else BALL_ALONG_M
    doc = {"show": True, "sel": 0, "node": -1,
           "zones": [{"arm": arm, "shape": shape, "x": x, "y": 0.0, "z": 0.0, "len": 0.0, "r": r, "yaw": 0.0, "pitch": 0.0, "name": "dk test ball"}]}
    tmp = os.path.join(folder, FILE + ".evp-new")
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(doc, f)
    os.replace(tmp, os.path.join(folder, FILE))
    print("put: one %.0f mm ball on the %s arm's shape %d, %.0f mm along its bone" % (r * 1000, "right" if arm == "R" else "left", shape, x * 1000))


def clear(folder):
    p = os.path.join(folder, FILE)
    if os.path.exists(p):
        os.replace(p, os.path.join(folder, OFF))
        print("clear: handzones.json set aside as " + OFF)
    else:
        print("clear: there was no handzones.json")


def run_check(folder):
    time.sleep(SETTLE_S)
    have = os.path.exists(os.path.join(folder, FILE))
    want = None
    if have:
        with open(os.path.join(folder, FILE), encoding="utf-8") as f:
            want = json.load(f)
    b = bridge_read(NAMES)
    st = state_read(folder)
    print("bridge: " + "  ".join("%s=%s" % (n.split(".", 1)[1], b.get(n, "?")) for n in NAMES))
    check(st is not None, "the state file is there and whole")
    if st is None:
        return
    hz = st.get("handzones") or {}
    print("state:  handzones=%s" % json.dumps(hz))
    check("spheres" in (st.get("tabs") or []), 'the tabs list holds "spheres"')
    if not have:
        check(b.get("spheres.n") == "0" and b.get("spheres.left") == "0" and b.get("spheres.right") == "0", "no file: no spheres, none placed")
        check(hz.get("n") == 0 and hz.get("sel_ok") is False, "the state says none, nothing picked")
        return
    zones = want.get("zones", [])
    left = sum(1 for z in zones if z.get("arm", "L").upper() != "R")
    check(b.get("spheres.n") == str(len(zones)), "the port read every sphere of the file (%d)" % len(zones))
    check(b.get("spheres.left") == str(left) and b.get("spheres.right") == str(len(zones) - left), "each arm got its own (%d left, %d right; nodes would add to these)" % (left, len(zones) - left))
    check(b.get("spheres.sel_ok") == "1" and hz.get("sel_ok") is True and hz.get("sel") == want.get("sel"), "the picked sphere is placed, and the state says so")
    arm_right = zones[want.get("sel", 0)].get("arm", "L").upper() == "R" if zones else False
    hand = st.get("rhand_w" if arm_right else "lhand_w")
    at = hz.get("sel_at")
    if hand and at:
        d = sum((at[i] - hand[i]) ** 2 for i in range(3)) ** 0.5
        check(d < NEAR_HAND_M, "its place in the room is %.0f cm from its hand's controller (under %.0f)" % (d * 100, NEAR_HAND_M * 100))
    else:
        check(False, "the state gives the picked sphere's place and its hand's (hands shown?)")
    q = hz.get("sel_q") or [0, 0, 0, 0]
    check(abs(sum(v * v for v in q) - 1.0) < 0.01, "its turn is a whole quaternion")


def main(argv):
    if len(argv) < 2:
        sys.exit(__doc__)
    folder = os.path.join(os.path.abspath(argv[0]), LINK)
    if not os.path.isdir(folder):
        sys.exit("no link folder in that build folder: " + LINK)
    if argv[1] == "put":
        put(folder, argv[2:])
    elif argv[1] == "clear":
        clear(folder)
    elif argv[1] == "check":
        run_check(folder)
        print("FAILS=%d" % g_fail)
        sys.exit(1 if g_fail else 0)
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
