"""dk_moves_all.py -- dk_moves.py with one gun after another in the right hand (DRK-039 / DRK-027, port b093, 2026-12-23).

    python dk_moves_all.py <build folder>              the default list: the .50, the SO2 and the five long guns
    python dk_moves_all.py <build folder> g15 g3 w1    g<N> = give.item N and take it, w<N> = holster.want N (dk_two_all.py)

The same preconditions as dk_moves.py: a level on the pretend headset, the robot's hands running, no app open. Each gun is
brought into the hand, waited for until it is drawn and its place is learned, then dk_moves.py runs on it. Per gun one
line at the end; exit 0 only when every gun passed. About 45 s a pistol, 20 s a long gun.
"""
import os, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_two_all as T            # bring(), get(), num(): the same way into the hand

DEFAULT = ["g15", "g16", "g3", "g5", "g1", "g2", "g4"]     # .50, SO2, assault, tactical, combat shotgun, riot shotgun, SMG
LEARNED_N = 60                    # gunmodel.rel_n past this: the place in the hand is learned
TRIES = 30
TRY_S = 0.5
IS_TABLE = {15: 1, 16: 2, 3: 8, 5: 9, 1: 6, 2: 7, 4: 5, 18: 10}   # give number -> the gun's row in vr_gun_table.cpp
ASKS_MOST = 8                     # a gun with no rounds is never kept in the hand by the game: give it rounds first
UID_S = 2.5                       # after an ask by uid: the new gun is drawn
POSE_S = 3.0                      # the gun's own hand pose is taken after about 2 s held


def take_right_one(want):
    """the drawn gun is table gun `want`, or each carried one is tried by its uid (the uids change whenever the game shuffles
    its two hands, so the list is read again before every ask)"""
    tried = set()
    for _ in range(ASKS_MOST):    # an ask can give every item a new uid, so "tried" alone never ends (2026-12-23)
        if T.num("gunmodel.gun") == want:
            return True
        left = [u for _, u, held in T.carried() if not held and u not in tried]
        if not left:
            return False
        tried.add(left[-1])       # the newest first
        T.bridge("set", "holster.want_uid", str(left[-1]))
        time.sleep(UID_S)
    return T.num("gunmodel.gun") == want


def main(argv):
    if not argv:
        sys.exit(__doc__)
    folder, list_ = argv[0], argv[1:] or DEFAULT
    results = []
    for what in list_:
        T.bring(what)
        want = IS_TABLE.get(int(what[1:])) if what[0] == "g" else None
        if want is not None and not take_right_one(want):
            print("=== %s: did not come into the hand" % what, flush=True)
            results.append((what, "not in the hand", 0, 0, 1))
            continue
        for _ in range(TRIES):
            if (T.num("gunmodel.rel_n") or 0) >= LEARNED_N:
                break
            time.sleep(TRY_S)
        time.sleep(POSE_S)
        name = str(T.get("gunmodel.gun_text")).split(":")[0].strip('"')
        print("=== %s: %s (table gun %s, model %s)" % (what, name, T.get("gunmodel.gun"), T.get("gun.model_a")), flush=True)
        r = subprocess.run([sys.executable, os.path.join(HERE, "dk_moves.py"), folder], capture_output=True, text=True)
        out = (r.stdout + r.stderr).splitlines()
        passes = sum(1 for l in out if l.strip().startswith("PASS"))
        fails = [l for l in out if l.strip().startswith("FAIL ")]
        for l in fails or ([] if r.returncode == 0 else out[-3:]):
            print("  " + l.strip(), flush=True)
        for l in out:
            if "DRAWN" in l or "table gun" in l or "drawn moved" in l or l.strip().startswith("PASS frame") and "rack_off" in l:
                if l.strip().startswith("PASS"):
                    print("  " + l.strip(), flush=True)
        results.append((what, name, passes, len(fails), r.returncode))
    print("---")
    for what, name, passes, fails, code in results:
        print("%-4s %-22s %2d passed, %d failed%s" % (what, name, passes, fails, "" if code == 0 or fails else " (NOT RUN)"))
    return 0 if all(c == 0 for *_, c in results) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
