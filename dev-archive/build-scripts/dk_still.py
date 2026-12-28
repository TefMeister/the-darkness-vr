"""dk_still.py -- does the gun stay put in a hand that stays put? (F-752: a pistol turned in the hand by itself every 12 s or so)

    python dk_still.py [seconds, default 60] [key=value ...]     in a level, port b132 or newer; key=value: bridge switches for the run

The pretend right hand is held still and level. The red dot lies on the drawn gun's barrel line (vr_pointers.cpp), so that line's
direction is the gun's own turn, read about 25 times a second with no picture taken. Prints every spell in which the gun was more than
LIMIT_DEG off its usual line: when, how long, how far. FAIL: any spell. The switches are put back."""
import math
import os
import statistics
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_dot as D  # noqa: E402
import dk_kick as K  # noqa: E402
import dk_shoot as G  # noqa: E402

LIMIT_DEG = 2.0
JOIN_S = 0.3


def main(argv):
    secs = next((float(a) for a in argv if a.replace(".", "").isdigit()), 60.0)
    sets = dict(a.split("=") for a in argv if "=" in a)
    if not K.in_level():
        sys.exit("no level on the headset yet: nothing run")
    G.hold(0.0, D.LEVEL_DEG, 0.0)
    time.sleep(2.0)
    was = {k: K.num(k) for k in sets}
    rows = []
    try:
        for k, v in sets.items():
            K.put(k, float(v))
        time.sleep(1.0)
        t0 = time.time()
        while time.time() - t0 < secs:
            v = K.vals("dot.yaw", "dot.pitch", "dot.set")
            rows.append((time.time() - t0, float(v["dot.yaw"]), float(v["dot.pitch"]), int(v["dot.set"])))
            time.sleep(0.02)
    finally:
        for k, v in was.items():
            K.put(k, v)
        K.hang_up()
        G.main(["pass"])
    yaw, pitch = statistics.median(r[1] for r in rows), statistics.median(r[2] for r in rows)
    spells = []
    for t, y, p, _ in rows:
        off = math.hypot(D.wrap(y - yaw), p - pitch)
        if off > LIMIT_DEG:
            if spells and t - spells[-1][1] < JOIN_S:
                spells[-1][1] = t
                spells[-1][2] = max(spells[-1][2], off)
                spells[-1][3] += 1
            else:
                spells.append([t, t, off, 1])
    print("%d looks in %.0f s, %d dots drawn; the gun turned by itself %d times" % (len(rows), secs, rows[-1][3] - rows[0][3], len(spells)))
    for a, b, off, n in spells:
        print("   at %5.1f s for %.2f s (%d looks): up to %.1f degrees" % (a, b - a, n, off))
    print("FAILS=%d" % (1 if spells else 0))
    return 1 if spells else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
