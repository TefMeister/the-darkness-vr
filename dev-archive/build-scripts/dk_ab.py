"""dk_ab.py -- which live switch gives how many eye pairs a second? (DRK-073, 2026-12-28)

    python dk_ab.py [--rounds 4] [--window 5] "off: mono.on=0" "on: mono.on=1" "half: mono.on=1 mono.every=2"

A level on the pretend headset, the game standing still. Every way is a name and bridge settings; they take turns, forwards and back, so
other work on the PC falls on all alike. The first one is what the others are compared with, and is set again at the end."""
import argparse
import statistics
import time

import dk_kick as K

SETTLE_S = 1.5


COUNTS = ("layer.submits", "layer.wait_us", "layer.play_us", "layer.close_us", "layer.queue_us", "layer.requests", "layer.requests_fast", "layer.pages", "layer.pages_same", "layer.caught")


def rate(secs, seen=None):
    c0 = [K.num(c) for c in COUNTS] if seen is not None else []
    n0, t0 = K.num("fingers.frames"), time.perf_counter()     # the hands are worked out once per eye
    time.sleep(secs)
    n1, t1 = K.num("fingers.frames"), time.perf_counter()
    if seen is not None:                                      # the drawing layer's own counts, per eye pair (b144 on)
        seen.append([(K.num(c) - x) / max((n1 - n0) / 2, 1) for c, x in zip(COUNTS, c0)])
    return (n1 - n0) / 2 / (t1 - t0)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rounds", type=int, default=4)
    p.add_argument("--window", type=float, default=5.0)
    p.add_argument("--layer", action="store_true", help="also the drawing layer's times and counts per eye pair")
    p.add_argument("ways", nargs="+")
    a = p.parse_args()
    ways = [(w.split(":", 1)[0], [s.split("=") for s in w.split(":", 1)[1].split()]) for w in a.ways]
    names = {k for _, sets in ways for k, _ in sets}
    first = {k: K.vals(k)[k] for k in names}
    got = {n: [] for n, _ in ways}
    seen = {n: [] for n, _ in ways}

    def use(sets):
        want = dict(first)
        want.update({k: v for k, v in sets})
        for k, v in want.items():
            K.say(k, v)
    try:
        for n in range(a.rounds):
            for name, sets in (ways if n % 2 == 0 else ways[::-1]):
                use(sets)
                time.sleep(SETTLE_S)
                got[name].append(rate(a.window, seen[name] if a.layer else None))
    finally:
        use([])
    base = statistics.median(got[ways[0][0]])
    for name, sets in ways:
        r = got[name]
        print("%-14s %s  middle %.1f pairs a second, %.1f ms (%+.0f %%)" % (name, " ".join("%5.1f" % x for x in r), statistics.median(r), 1000 / statistics.median(r), 100 * (statistics.median(r) / base - 1)))
        if a.layer:
            m = [statistics.median(col) for col in zip(*seen[name])]
            print("%14s a pair: %.1f lists; ms waiting for pipelines %.2f, playing %.2f, closing %.2f, queue %.2f; %.0f memory requests, %.0f fast; %.0f pages up, %.0f the same as before, %.0f writes caught" % ("", m[0], m[1] / 1e3, m[2] / 1e3, m[3] / 1e3, m[4] / 1e3, m[5], m[6], m[7], m[8], m[9]))


if __name__ == "__main__":
    main()
