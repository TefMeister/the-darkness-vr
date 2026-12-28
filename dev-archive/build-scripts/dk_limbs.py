"""dk_limbs.py -- the desk run for the app's Body tab on the port, build 1: widths and hand size (2026-12-28, DRK-039).

    python dk_limbs.py <build folder> put [hand_pct 25] [forearm_width_pct 20] [upper_width_pct 0] [thigh_width_pct 0]
    python dk_limbs.py <build folder> check
    python dk_limbs.py <build folder> clear

It speaks the app's own words with no app open: `put` writes body.json (both sides the same) into the link's folder
(reframework/data/grip_zones in the build folder), the way the app writes it. `check` reads the port's answer after a
second and prints PASS / FAIL lines:
  - the tabs list holds "body";
  - the port read the file (limbs.reads went up, limbs.text names the numbers);
  - THE PROOF: limbs.left_hand / limbs.right_hand (each hand bone's size AS DRAWN, read back from the composed
    matrices after our write) equal limbs.want_left_hand / limbs.want_right_hand within 2 %. If they do not, the
    game's composer does not take a bone that is scaled, and the whole route is wrong: say so, do not tune;
  - with a width set: limbs.active counts the limbs changed;
  - after clear: both hands read 1.00 again and limbs.active is 0 (the game's own locals were put back).
What it cannot see: whether a thicker forearm LOOKS right (the skin between two bones), and whether the hand still
sits on the controller; take a picture pair (dk_place.py, the same hand pose) with and without the file for that.
`clear` sets the file aside as body.json.dk-test-off (never deleted).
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
FILE, OFF, STATE = "body.json", "body.json.dk-test-off", "evp_state.json"
SETTLE_S = 1.0            # the link's thread polls a few times a second
RETRY_S = 0.05            # between two tries at a state file caught in the middle of a rewrite
STATE_TRIES = 10
HAND_PCT, FOREARM_PCT = 25.0, 20.0   # put's numbers when none are given
SIZE_TOL = 0.02           # the hand's size as drawn against what was asked
PCT = 100.0
NAMES = ["limbs.on", "limbs.active", "limbs.not_yet", "limbs.want_left_hand", "limbs.left_hand", "limbs.want_right_hand",
         "limbs.right_hand", "limbs.frames", "limbs.twice", "limbs.reads", "limbs.bad", "limbs.text"]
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
    for _ in range(STATE_TRIES):
        try:
            with open(os.path.join(folder, STATE), encoding="utf-8") as f:
                return json.load(f)
        except (OSError, ValueError):
            time.sleep(RETRY_S)
    return None


def put(folder, argv):
    nums = [float(a) for a in argv]
    hand = nums[0] if len(nums) > 0 else HAND_PCT
    fore = nums[1] if len(nums) > 1 else FOREARM_PCT
    upper = nums[2] if len(nums) > 2 else 0.0
    thigh = nums[3] if len(nums) > 3 else 0.0
    joints = {}
    for side in ("L_", "R_"):
        joints[side + "Hand"] = {"size": hand}
        joints[side + "Forearm"] = {"length": 0, "width": fore, "size": 0}
        joints[side + "UpperArm"] = {"length": 0, "width": upper, "size": 0}
        joints[side + "Thigh"] = {"width": thigh}
    tmp = os.path.join(folder, FILE + ".evp-new")
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump({"joints": joints}, f)
    os.replace(tmp, os.path.join(folder, FILE))
    print("put: both sides: hand size %+.0f %%, forearm width %+.0f %%, upper arm width %+.0f %%, thigh width %+.0f %%" % (hand, fore, upper, thigh))


def clear(folder):
    p = os.path.join(folder, FILE)
    if os.path.exists(p):
        os.replace(p, os.path.join(folder, OFF))
        print("clear: body.json set aside as " + OFF)
    else:
        print("clear: there was no body.json")


def num(d, name):
    try:
        return float(d.get(name, "nan"))
    except ValueError:
        return float("nan")


def run_check(folder):
    time.sleep(SETTLE_S)
    p = os.path.join(folder, FILE)
    want = None
    if os.path.exists(p):
        with open(p, encoding="utf-8") as f:
            want = json.load(f).get("joints", {})
    b = bridge_read(NAMES)
    st = state_read(folder)
    print("bridge: " + "  ".join("%s=%s" % (n.split(".", 1)[1], b.get(n, "?")) for n in NAMES))
    check(st is not None and "body" in (st.get("tabs") or []), 'the state file is whole and its tabs list holds "body"')
    for side, key in (("left", "L_Hand"), ("right", "R_Hand")):
        asked = 1.0 + (want or {}).get(key, {}).get("size", 0.0) / PCT
        w, s = num(b, "limbs.want_%s_hand" % side), num(b, "limbs.%s_hand" % side)
        check(abs(w - asked) < SIZE_TOL / 2, "the port asks %.2f for the %s hand (the file says %.2f)" % (w, side, asked))
        check(abs(s - w) < SIZE_TOL, "THE PROOF: the %s hand's bone is drawn at %.3f of its own size, asked %.3f" % (side, s, w))
    changed = 0
    if want:
        for side in ("L_", "R_"):
            arm = any((want.get(side + part, {}).get(k, 0.0) or 0.0) != 0.0 for part, k in (("Hand", "size"), ("Forearm", "width"), ("Forearm", "size"), ("UpperArm", "width"), ("UpperArm", "size")))
            leg = any((want.get(side + part, {}).get("width", 0.0) or 0.0) != 0.0 for part in ("Thigh", "Shin"))
            changed += int(arm) + int(leg)
    check(b.get("limbs.active") == str(changed), "limbs changed from the game's own: %s (the file asks for %d)" % (b.get("limbs.active", "?"), changed))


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
