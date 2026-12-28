"""dk_limbs.py -- the desk run for the app's Body tab on the port: widths and hand size (build 1), the arm's lengths and
the shoulder (build 2) (2026-12-28, DRK-039).

    python dk_limbs.py <build folder> put [hand_pct 25] [forearm_width_pct 20] [upper_width_pct 0] [thigh_width_pct 0]
    python dk_limbs.py <build folder> put upper=25 fore=25 shoulder=20 [hand=.. fore_w=.. upper_w=.. fore_s=.. upper_s=.. thigh_w=..]
    python dk_limbs.py <build folder> check
    python dk_limbs.py <build folder> control      with lengths put: the check that MUST fail when the solve is not told
    python dk_limbs.py <build folder> clear

It speaks the app's own words with no app open: `put` writes body.json (both sides the same) into the link's folder
(reframework/data/grip_zones in the build folder), the way the app writes it. The first form is build 1's; the second
sets only what is named (upper / fore / shoulder = lengths, _w = width, _s = size, percent). `check` reads the port's
answer after a second and prints PASS / FAIL lines:
  - the tabs list holds "body";
  - the port read the file (limbs.reads went up, limbs.text names the numbers);
  - THE PROOF of build 1: limbs.left_hand / limbs.right_hand (each hand bone's size AS DRAWN, read back from the composed
    matrices after our write) equal limbs.want_left_hand / limbs.want_right_hand within 2 %;
  - THE PROOF of build 2: each hand's grip point as drawn is on the place the game wanted it (limbs.grip_off_* under 0.05
    units, whatever the file says) while the drawn lengths (limbs.upper_len_* ...) are the asked ones. A hand asked to
    reach further than the arm is long (limbs.reach_* over 1) is not judged: move it closer;
  - limbs.odd_moves is 0 and limbs.pull is 0 (two things the reading of the game's code says);
  - with a width or a length set: limbs.active counts the limbs changed;
  - after clear: both hands read 1.00 again, the lengths are the game's own and limbs.active is 0.
`control` sets limbs.solve = 0 (the bones are stretched, the solve is not told), reads grip_off, and puts it back: the
grip has to go off by more than 0.3 units. If it stays on, grip_off does not measure what it says: stop, do not tune.
What it cannot see: whether a longer arm LOOKS right (the skin at the elbow and the shoulder); take a picture pair
(dk_place.py, the same hand pose) with and without the file for that.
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
LEN_TOL = 0.02            # units: a drawn length against the asked one
GRIP_TOL = 0.05           # units: the grip point as drawn against the place the game wanted
CONTROL_OFF = 0.3         # units: at least this far off when the solve is not told
READS = 5                 # grip_off is read this often, a tenth of a second apart; the worst counts
READ_EVERY_S = 0.1
PCT = 100.0
SIDES = ("left", "right")
OWN_LEN = {"shoulder": 5.296, "upper": 8.800, "fore": 8.400}   # units, the player's own model
NAMED = {"hand": ("Hand", "size"), "upper": ("UpperArm", "length"), "fore": ("Forearm", "length"), "shoulder": ("Shoulder", "length"),
         "upper_w": ("UpperArm", "width"), "fore_w": ("Forearm", "width"), "upper_s": ("UpperArm", "size"), "fore_s": ("Forearm", "size"),
         "thigh_w": ("Thigh", "width")}
NAMES = ["limbs.on", "limbs.solve", "limbs.active", "limbs.not_yet", "limbs.want_left_hand", "limbs.left_hand", "limbs.want_right_hand",
         "limbs.right_hand", "limbs.frames", "limbs.told", "limbs.twice", "limbs.odd_moves", "limbs.pull", "limbs.reads", "limbs.bad", "limbs.text"]
ARM = ["limbs.grip_off_%s", "limbs.reach_%s"] + ["limbs.%s%s_%s" % (a, b, "%s") for l in OWN_LEN for a, b in ((l, "_len"), ("want_" + l, ""))]
g_fail = 0
g_bridge = None


def check(ok, what):
    global g_fail
    print("  %s %s" % ("PASS" if ok else "FAIL", what))
    g_fail += 0 if ok else 1


def ask(line):
    global g_bridge
    if g_bridge is None:
        import bridge_client as B
        g_bridge = B.Bridge(B.resolve("darknessrecomp.exe"))
    r = g_bridge.request(line)
    return str(getattr(r, "text", r))


def bridge_read(names):
    out = {}
    for line in ask("get " + " ".join(names)).splitlines():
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
    joints = {}
    if any("=" in a for a in argv):
        want = {}
        for a in argv:
            k, _, v = a.partition("=")
            if k not in NAMED:
                sys.exit("not a part: %s (one of %s)" % (k, " ".join(sorted(NAMED))))
            want[k] = float(v)
    else:
        nums = [float(a) for a in argv] + [None] * 4
        want = {"hand": HAND_PCT if nums[0] is None else nums[0], "fore_w": FOREARM_PCT if nums[1] is None else nums[1],
                "upper_w": nums[2] or 0.0, "thigh_w": nums[3] or 0.0}
    for side in ("L_", "R_"):
        for part in ("UpperArm", "Forearm"):
            joints[side + part] = {"length": 0, "width": 0, "size": 0}
        for k, v in want.items():
            part, key = NAMED[k]
            joints.setdefault(side + part, {})[key] = v
    tmp = os.path.join(folder, FILE + ".evp-new")
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump({"joints": joints}, f)
    os.replace(tmp, os.path.join(folder, FILE))
    print("put: both sides: " + ", ".join("%s %s %+.0f %%" % (NAMED[k][0], NAMED[k][1], v) for k, v in want.items()))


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


def asked(want, part, key):
    return 1.0 + (want.get(part, {}).get(key, 0.0) or 0.0) / PCT


def want_read(folder):
    p = os.path.join(folder, FILE)
    if not os.path.exists(p):
        return {}
    with open(p, encoding="utf-8") as f:
        return json.load(f).get("joints", {})


def grips(side):
    """the worst grip_off of a few reads and the furthest reach; None when the arm was not solved in one of them"""
    off = reach = 0.0
    for _ in range(READS):
        b = bridge_read(["limbs.grip_off_" + side, "limbs.reach_" + side])
        o, r = num(b, "limbs.grip_off_" + side), num(b, "limbs.reach_" + side)
        if not o >= 0.0:
            return None, r
        off, reach = max(off, o), max(reach, r)
        time.sleep(READ_EVERY_S)
    return off, reach


def run_check(folder):
    time.sleep(SETTLE_S)
    want = want_read(folder)
    b = bridge_read(NAMES)
    arms = {side: bridge_read([n % side for n in ARM]) for side in SIDES}
    st = state_read(folder)
    print("bridge: " + "  ".join("%s=%s" % (n.split(".", 1)[1], b.get(n, "?")) for n in NAMES))
    check(st is not None and "body" in (st.get("tabs") or []), 'the state file is whole and its tabs list holds "body"')
    for side, pre in (("left", "L_"), ("right", "R_")):
        size = asked(want, pre + "Hand", "size")
        w, s = num(b, "limbs.want_%s_hand" % side), num(b, "limbs.%s_hand" % side)
        check(abs(w - size) < SIZE_TOL / 2, "the port asks %.2f for the %s hand (the file says %.2f)" % (w, side, size))
        check(abs(s - w) < SIZE_TOL, "THE PROOF: the %s hand's bone is drawn at %.3f of its own size, asked %.3f" % (side, s, w))
        factor = {"shoulder": asked(want, pre + "Shoulder", "length"),
                  "upper": asked(want, pre + "UpperArm", "length") * asked(want, pre + "UpperArm", "size"),
                  "fore": asked(want, pre + "Forearm", "length") * asked(want, pre + "Forearm", "size")}
        for l, own in OWN_LEN.items():
            seen, port = num(arms[side], "limbs.%s_len_%s" % (l, side)), num(arms[side], "limbs.want_%s_%s" % (l, side))
            check(abs(port - own * factor[l]) < LEN_TOL and abs(seen - port) < LEN_TOL,
                  "the %s %s: drawn %.3f units, the port asks %.3f, the file means %.3f" % (side, {"shoulder": "shoulder's way", "upper": "upper arm", "fore": "forearm"}[l], seen, port, own * factor[l]))
        off, reach = grips(side)
        if off is None:
            check(False, "the %s arm is not solved (grip_off -1): both pretend hands have to be shown" % side)
        elif reach >= 1.0:
            print("  ---- the %s hand is asked to reach %.2f of the arm: not judged, move it closer" % (side, reach))
        else:
            check(off < GRIP_TOL, "THE PROOF: the %s grip point is drawn %.4f units off the place the game wanted (reach %.2f)" % (side, off, reach))
    check(b.get("limbs.odd_moves") == "0" and abs(num(b, "limbs.pull")) < 1e-6, "no arm bone was moved by the game itself (odd_moves %s) and character+10396 is 0 (pull %s)" % (b.get("limbs.odd_moves", "?"), b.get("limbs.pull", "?")))
    changed = 0
    for side in ("L_", "R_"):
        part = lambda p: any((v or 0.0) != 0.0 for v in want.get(side + p, {}).values())
        changed += int(any(part(p) for p in ("Shoulder", "UpperArm", "Forearm", "Hand"))) + int(any(part(p) for p in ("Thigh", "Shin")))
    check(b.get("limbs.active") == str(changed), "limbs changed from the game's own: %s (the file asks for %d)" % (b.get("limbs.active", "?"), changed))


def run_control(folder):
    want = want_read(folder)
    if not any((want.get(s + p, {}).get(k, 0.0) or 0.0) != 0.0 for s in ("L_", "R_") for p, k in (("Shoulder", "length"), ("UpperArm", "length"), ("Forearm", "length"))):
        sys.exit("no length in body.json: put one first (put upper=25 fore=25)")
    try:
        ask("set limbs.solve 0")
        time.sleep(SETTLE_S)
        if bridge_read(["limbs.solve"]).get("limbs.solve") != "0":
            sys.exit("limbs.solve could not be set")
        for side in SIDES:
            off, _ = grips(side)
            check(off is not None and off > CONTROL_OFF, "THE CONTROL: not told, the %s grip point is %s units off (has to be over %.1f)" % (side, "?" if off is None else "%.2f" % off, CONTROL_OFF))
    finally:
        ask("set limbs.solve 1")
    time.sleep(SETTLE_S)
    check(bridge_read(["limbs.solve"]).get("limbs.solve") == "1", "limbs.solve is 1 again")
    for side in SIDES:
        off, reach = grips(side)
        check(off is not None and (off < GRIP_TOL or reach >= 1.0), "told again, the %s grip point is %s units off (reach %.2f)" % (side, "?" if off is None else "%.4f" % off, reach))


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
    elif argv[1] in ("check", "control"):
        (run_check if argv[1] == "check" else run_control)(folder)
        print("FAILS=%d" % g_fail)
        sys.exit(1 if g_fail else 0)
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
