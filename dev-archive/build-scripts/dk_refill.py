"""dk_refill.py -- a hand reload that really fills the gun, with two pistols of one kind (DRK-066; port b103, 2026-12-26).

    python dk_refill.py [rounds, default 3]

The game must be in NY3_Mansion on the pretend headset (dk_place.py --keep) with the 1911 and a second 1911 (the level's
own start). Each round: the 1911 in hand, three shots, a quick B (the magazine out), dk_reload.py's hand reload, then the
gun's rounds are read: it must be full again. With two guns of a kind the second one is the hidden left gun (inventory 2),
so this is the check that the reload still finds it. PASS / FAIL per line, exit 0 = all passed. Six to ten shots fired
at the sea; no save touched.
"""
import re, subprocess, sys, time, os

import dk_dc as D
import dk_wheel as W
import bridge_client as B
import vb_input as I

SHOTS, FIRE_S, GAP_S = 3, 0.15, 0.6
WARM_S = 22.0
HERE = os.path.dirname(os.path.abspath(__file__))
LEFT = re.compile(r"inv2\(\d+\): \*?#513 uid -?\d+ class \d+ f2 0x[0-9A-F]+ \[(-?\d+)/")
HELD = re.compile(r"\*#1 uid -?\d+ class \d+ f2 0x[0-9A-F]+ \[(-?\d+)/(-?\d+)")


def rounds(b):
    m = HELD.search(str(b.get("holster.inv")["holster.inv"]).split("|")[0])
    return (int(m[1]), int(m[2])) if m else None


def main(argv):
    n = int(argv[0]) if argv else 3
    with B.Bridge(B.resolve("darknessrecomp.exe")) as b:
        try:
            print("DRK-066: the hand reload fills the gun from the second gun of its kind", flush=True)
            D.frame()
            D.take(b, 1)
            time.sleep(WARM_S)   # F-364: the first pistol of a level drops out of the hand within a minute; asked again it stays
            for r in range(n):
                D.frame()
                if not D.take(b, 1) or D.in_hand(b) != (D.PISTOL, 7):
                    D.check(False, "NOT TESTED: the 1911 did not come into the hand: %s" % (D.in_hand(b),))
                    return
                for _ in range(SHOTS):
                    W.hold(FIRE_S, -1, 1, trigger=1.0)
                    W.hold(GAP_S, -1, 1)
                shot = rounds(b)
                swaps = D.num(b, "reload.swaps")
                W.hold(D.TAP_S, -1, 1, b=True)
                W.hold(D.AFTER_S, -1, 1)
                subprocess.run([sys.executable, os.path.join(HERE, "dk_reload.py")], capture_output=True)
                time.sleep(D.AFTER_S)
                now = rounds(b)
                D.check(shot is not None and shot[0] < shot[1], "round %d: shots fired, the gun at %s" % (r + 1, shot))
                m = LEFT.search(str(b.get("holster.inv")["holster.inv"]))
                left = int(m[1]) if m else None       # the hidden left gun's rounds; None = it lies in inventory 0
                D.check(now is not None and (now[0] == now[1] or left == 1),
                        "round %d: full again, or the hidden gun is down to its last round: gun %s, hidden %s | %s" % (r + 1, now, left, b.get("reload.text")))
                D.check(left is None or left >= 1, "round %d: the hidden left gun is never emptied: %s" % (r + 1, left))
        finally:
            I.write(I.Input().mode(poses="pass", buttons="pass"))
    print("%d failed" % D.fails)
    return 1 if D.fails else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
