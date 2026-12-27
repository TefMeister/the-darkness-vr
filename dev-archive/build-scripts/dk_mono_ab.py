"""dk_mono_ab.py -- the side picture once per pair (DRK-073 stage 1), off against on in one run (2026-12-27).

    python dk_mono_ab.py [label] [--rounds 2] [--seconds 8] [--var mono.every --off 1 --on 2]

The game must be in a level (port b111 or later, SDK patch 24). Switches mono.on 0 / 1 in turn and counts the frames
the drawing thread began in each stretch (mono.asked), so frames a second and eye pairs a second, off and on, in the
same place a few seconds apart. Leaves mono.on as it found it.
"""
import argparse, time

import dk_two_all as T

SETTLE_S = 1.0           # after a switch, before the count starts


def n(name):
    return int(float(T.get(name).strip('"') or 0))


def stretch(var, value, seconds):
    T.bridge("set", var, value)
    time.sleep(SETTLE_S)
    a0, f0, t0 = n("mono.asked"), n("mono.frames"), time.time()
    time.sleep(seconds)
    a1, f1, t1 = n("mono.asked"), n("mono.frames"), time.time()
    dt = t1 - t0
    return (a1 - a0) / dt, (f1 - f0) / dt


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("label", nargs="?", default="")
    ap.add_argument("--rounds", type=int, default=2)
    ap.add_argument("--seconds", type=float, default=8.0)
    ap.add_argument("--var", default="mono.on", help="the switch that is compared (mono.every: --off 1 --on 2)")
    ap.add_argument("--off", default="0")
    ap.add_argument("--on", default="1")
    a = ap.parse_args()
    was = n(a.var)
    off, on = [], []
    try:
        for r in range(a.rounds):
            fo, _ = stretch(a.var, a.off, a.seconds)
            fn, left_out = stretch(a.var, a.on, a.seconds)
            off.append(fo)
            on.append(fn)
            print("%s round %d: off %.1f frames/s (%.1f pairs) | on %.1f frames/s (%.1f pairs), %.1f frames/s left the side picture out"
                  % (a.label, r + 1, fo, fo / 2, fn, fn / 2, left_out), flush=True)
    finally:
        T.bridge("set", a.var, str(was))
    mo, mn = sum(off) / len(off), sum(on) / len(on)
    print("%s MEAN: off %.1f pairs/s, on %.1f pairs/s: %+.0f %%" % (a.label, mo / 2, mn / 2, 100.0 * (mn - mo) / mo if mo else 0.0))


if __name__ == "__main__":
    main()
