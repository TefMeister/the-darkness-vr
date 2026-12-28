"""dk_stairs.py -- does the drawn Jackie keep his hands while he climbs? (DRK-088, F-722: "my gun teleport jumps around when going up on stairs")

    python dk_place.py <test build> NY1_Chinatown rtv <prefix> --keep     (he stands at the foot of the subway stairs)
    python dk_stairs.py [rounds]                                          port b127 or newer; about 12 s a round and a rule

The port feeds the controllers to the player's two copies: the drawn one and one stepped 30 times a second that is never drawn.
Each round walks up (left stick forward) and back down (stick back) under two rules in the SAME build:
  old   ik.same = 8, ik.prefer_drawn = 0   (until b126: the nearer copy is picked, the other fed if at most 8 units further)
  new   ik.same = 25, ik.prefer_drawn = 1
and counts the drawn copy's arm solves left without our hands (ik.drawn_missed of ik.drawn_calls): each is a frame in which hand
and gun go to the game's own pose. The climb is read from the camera's height, so a walk into a wall does not count.
FAIL: the new rule misses any while he really climbed, or the old rule never missed (then this run shows nothing)."""
import os, re, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.expanduser("~/github-backups/mcp-game-bridge-cubed/server"))
import dk_kick as K
import dk_own as O

WALK_S = 3.0            # one way
REST_S = 0.7
CLIMB_U = 40.0          # world units (1 m): less than this was no climb
RULES = {"old": (8.0, 0), "new": (25.0, 1)}
READ = ("ik.drawn_calls", "ik.drawn_missed", "ik.own_refused", "ik.set", "ik.player", "ik.last", "ik.dist")


def snap():
    v = K.vals(*READ)
    cam = re.search(r"cam\(([-\d. ]+)\)", v.get("ik.last", ""))
    v["z"] = float(cam.group(1).split()[2]) if cam else float("nan")
    v["below"] = [(m.group(1), float(m.group(2)), float(m.group(3))) for m in
                  re.finditer(r"([0-9A-F]{8}):(-?[\d.]+)\(plan [-\d.]+ below (-?[\d.]+)\)", v.get("ik.dist", ""))
                  if 0 < float(m.group(2)) < 80]
    return v


def leg(stick):
    a = snap()
    O.hands(stick=stick)
    gap, picked, end = 0.0, set(), time.time() + WALK_S
    while time.time() < end:
        v = snap()
        picked.add(v["ik.player"])
        d = [x[1] for x in v["below"]]
        if len(d) == 2:
            gap = max(gap, abs(d[0] - d[1]))
        time.sleep(0.02)
    O.hands()
    b = snap()
    time.sleep(REST_S)
    n = lambda k: int(b[k]) - int(a[k])
    return {"dz": b["z"] - a["z"], "calls": n("ik.drawn_calls"), "missed": n("ik.drawn_missed"), "refused": n("ik.own_refused"),
            "gap": gap, "picked": len(picked)}


def main(argv):
    rounds = int(argv[0]) if argv else 2
    if not K.in_level(60):
        sys.exit("no level is up")
    fails, old_missed, climbed = 0, 0, 0
    O.head()
    O.hands()
    try:
        for r in range(rounds):
            for rule, (same, prefer) in RULES.items():
                K.put("ik.same", same)
                K.put("ik.prefer_drawn", prefer)
                for way, stick in (("up", (0.0, 1.0)), ("down", (0.0, -1.0))):
                    g = leg(stick)
                    real = abs(g["dz"]) >= CLIMB_U
                    print("  %s  %-4s height %+6.1f  drawn solves %4d, without our hands %4d  | refused %3d, copies up to %.1f apart, picked %d copies%s"
                          % (rule, way, g["dz"], g["calls"], g["missed"], g["refused"], g["gap"], g["picked"], "" if real else "  (no climb)"), flush=True)
                    if real and rule == "old":
                        old_missed += g["missed"]
                    if real and rule == "new":
                        climbed += 1
                        fails += g["missed"] > 0
    finally:
        O.hands()
        K.put("ik.same", RULES["new"][0])
        K.put("ik.prefer_drawn", RULES["new"][1])
        K.hang_up()
    print("the old rule lost %d solves on the stairs; the new rule walked them %d times, %d of them with a loss" % (old_missed, climbed, fails))
    ok = fails == 0 and climbed >= rounds and old_missed > 0
    print("PASS" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
