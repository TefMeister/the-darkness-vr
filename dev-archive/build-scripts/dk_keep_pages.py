"""dk_keep_pages.py -- is it safe to leave the game's memory on the card (layer.keep_pages, SDK patch 25)? (DRK-073, 2026-12-28)

    python dk_keep_pages.py <picture folder>

A level on the pretend headset. With the switch on and the look on, the game stands, walks, turns and shoots; every page that changed
although no write was caught counts as MISSED (each is named in the port's log as "DK keep pages"). In between, after the walk, the rate both ways. About 60 s. A street with enemies: no-damage cheat first (dk_god.py)."""
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_kick as K  # noqa: E402
import dk_own as O  # noqa: E402
import vb_sim  # noqa: E402

READ = ("layer.pages", "layer.pages_same", "layer.missed", "layer.caught", "fingers.frames")


def watch(name, do, secs):
    a, t0 = [K.num(x) for x in READ], time.perf_counter()
    do()
    time.sleep(max(0.0, secs - (time.perf_counter() - t0)))
    b, dt = [K.num(x) for x in READ], time.perf_counter() - t0
    pairs = max((b[4] - a[4]) / 2, 1)
    print("%-22s %5.1f pairs a second | a pair: %4.0f pages up, %4.1f writes caught | MISSED %d" % (name, pairs / dt, (b[0] - a[0]) / pairs, (b[3] - a[3]) / pairs, b[2] - a[2]), flush=True)
    return b[2] - a[2]


def main():
    folder = sys.argv[1]
    os.makedirs(folder, exist_ok=True)
    K.in_level(30)
    old = K.vals("layer.keep_pages")["layer.keep_pages"]
    K.say("layer.keep_pages", 1)
    K.say("layer.look", 1)
    time.sleep(1)
    missed = 0

    def stick(x, y, secs):
        def go():
            O.hands(stick=(x, y))
            time.sleep(secs)
            O.hands()
        return go

    def turn():
        O.hands(rstick=(0.6, 0.0))
        time.sleep(3)
        O.hands()

    def shoot():
        for _ in range(8):
            K.tap()
            time.sleep(0.35)
    def both_ways():
        K.hang_up()
        print(subprocess.run([sys.executable, os.path.join(HERE, "dk_ab.py"), "--layer", "--rounds", "3", "--window", "2.5", "before: layer.keep_pages=0 layer.fast_requests=0 layer.look=0", "keep: layer.keep_pages=1 layer.fast_requests=0 layer.look=0", "keep+fast: layer.keep_pages=1 layer.fast_requests=1 layer.look=0"], capture_output=True, text=True).stdout, flush=True)

    try:
        missed += watch("standing", lambda: None, 5)
        missed += watch("walking forward", stick(0.0, 0.9, 4), 5)
        vb_sim.screenshot(os.path.join(folder, "walked.png"), 2.0)
        both_ways()
        missed += watch("turning", turn, 4)
        missed += watch("shooting", shoot, 5)
        vb_sim.screenshot(os.path.join(folder, "shot.png"), 2.0)
        missed += watch("walking back", stick(0.0, -0.9, 3), 4)
    finally:
        K.say("layer.look", 0)
        K.say("layer.keep_pages", old)
    print("missed in all:", missed)


if __name__ == "__main__":
    main()
