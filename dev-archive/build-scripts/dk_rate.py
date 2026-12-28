"""dk_rate.py -- how fast does a gun fire, and how many rounds does a shot take? (DRK-081: "the rifles fire too quickly and deplete too quickly")

    python dk_rate.py g9 g10 g4 ...        in a level on the pretend headset (dk_place.py ... --keep); about 12 s a gun

The trigger is held for a whole magazine and the round counter is read some hundred times a second. Printed per gun: rounds a
second (the middle of the gaps), the shortest gap, rounds taken at a time, seconds a magazine lasts, the game's ticks a second."""
import os
import statistics
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_dot as D  # noqa: E402
import dk_kick as K  # noqa: E402
import dk_shoot as G  # noqa: E402

LONGEST_S = 9.0
DRY_S = 1.2               # no round for this long: the magazine is out (or it is no automatic)


def one(what):
    want = K.A.IS_TABLE.get(int(what[1:]))
    if want is None or not K.A.take_right_one(want):
        K.A.T.bring(what)
        if want is not None:
            K.A.take_right_one(want)
    G.hold(0.0, D.LEVEL_DEG, 0.0)
    time.sleep(2.0)
    K.refill(what, 15)
    G.hold(0.0, D.LEVEL_DEG, 0.0)
    time.sleep(1.0)
    v = K.vals("gunmodel.gun_text", "reload.rounds", "kick.tick")
    name, n, tick0, t0 = v["gunmodel.gun_text"].split(":")[0], int(v["reload.rounds"]), float(v["kick.tick"]), time.time()
    first, hits, looks = n, [], 0
    G.hold(0.0, D.LEVEL_DEG, 0.0, 1.0)
    while time.time() - t0 < LONGEST_S:
        r = int(K.vals("reload.rounds")["reload.rounds"])
        now = time.time()
        looks += 1
        if r != n:
            hits.append((now, n - r))
            n = r
        if now - (hits[-1][0] if hits else t0) > DRY_S:
            break
    G.hold(0.0, D.LEVEL_DEG, 0.0)
    ticks = (float(K.vals("kick.tick")["kick.tick"]) - tick0) / (time.time() - t0)
    gaps = [b[0] - a[0] for a, b in zip(hits, hits[1:])]
    if len(gaps) < 3:
        print("%-22s %d rounds, %d shots seen: no automatic, or empty" % (name, first, len(hits)))
        return
    mid = statistics.median(gaps)
    print("%-22s %4.1f shots a second (gap %3.0f ms, shortest %3.0f), %s round(s) a shot, %d rounds in %.1f s; %.1f ticks a second, %d looks" % (
        name, 1.0 / mid, mid * 1000, min(gaps) * 1000, "/".join(sorted({str(h[1]) for h in hits})), sum(h[1] for h in hits), hits[-1][0] - hits[0][0], ticks, looks), flush=True)


def main(argv):
    if not argv:
        sys.exit(__doc__)
    if not K.in_level():
        sys.exit("no level on the headset yet: nothing run")
    try:
        for what in argv:
            one(what)
            K.hang_up()
    finally:
        K.hang_up()
        G.main(["pass"])


if __name__ == "__main__":
    main(sys.argv[1:])
