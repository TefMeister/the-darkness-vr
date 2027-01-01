"""dk_card_run.py -- one place measured with the card's own time stamps, the timer off, lean and full taking turns (DRK-073).

    python dk_card_run.py <ledger path> <tag> [--rounds 3] [--frames 8] [--rate 6]

A level on the pretend headset, the game standing still, started with DK_PASS_LEDGER=<ledger path> on a drawing layer
that has SDK patch 26. Each round records three times, a few seconds apart:
    off   the pass ledger alone (no stamps)          -> the drawing thread's time for a frame
    lean  stamps at the swaps only (card mode 1)     -> the card's time for a frame, almost unstamped
    full  a stamp round every pass (card mode 2)     -> the table
and the rate (eye pairs a second, from the port's own counter) is read before, between and after. Printed: the rate,
what the full stamps cost the drawing thread and the card against off and lean, and the table of the last full one.
The files stay beside the ledger path as <path>.<tag>-off1.tsv, -lean1, -full1, ...
"""
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_card  # noqa: E402
import dk_kick as K  # noqa: E402
import dk_passes  # noqa: E402

RATE_VAR = "fingers.frames"   # the hands are worked out once per eye
LEVEL_WAIT_S = 30            # how long to wait for the game to be in a level
BETWEEN_S = 1.0              # a breath between two recordings
ROUNDS, FRAMES, RATE_S = 3, 8, 6.0   # the defaults: rounds, frames a recording, seconds a rate reading


def rate(secs):
    a, t0 = K.num(RATE_VAR), time.perf_counter()
    time.sleep(secs)
    b, dt = K.num(RATE_VAR), time.perf_counter() - t0
    K.hang_up()
    return (b - a) / 2 / dt


def arm(path, tag, frames, mode):
    if mode == 0:
        cmd = [sys.executable, os.path.join(HERE, "dk_passes.py"), "arm", path, "--frames", str(frames), "--tag", tag]
    else:
        cmd = [sys.executable, os.path.join(HERE, "dk_card.py"), "arm", path, "--frames", str(frames), "--tag", tag, "--mode", str(mode)]
    out = subprocess.run(cmd, capture_output=True, text=True).stdout.strip().splitlines()
    if not out or not out[0].endswith(".tsv"):
        sys.exit("arm failed for %s: %s" % (tag, " | ".join(out)))
    return out[0]


def thread_ms(ledger):
    _, frames = dk_passes.load(ledger)
    return [f.ms for f in frames]


def mean(x):
    return sum(x) / len(x) if x else 0.0


def main(argv):
    if len(argv) < 3:
        sys.exit(__doc__)
    path, tag = argv[1], argv[2]
    rounds = int(argv[argv.index("--rounds") + 1]) if "--rounds" in argv else ROUNDS
    frames = int(argv[argv.index("--frames") + 1]) if "--frames" in argv else FRAMES
    secs = float(argv[argv.index("--rate") + 1]) if "--rate" in argv else RATE_S
    K.in_level(LEVEL_WAIT_S)
    K.hang_up()
    rates = [rate(secs)]
    thread = {"off": [], "lean": [], "full": []}
    card = {"lean": [], "full": []}
    last_full = ""
    for r in range(1, rounds + 1):
        for name, mode in (("off", 0), ("lean", 1), ("full", 2)):
            ledger = arm(path, "%s-%s%d" % (tag, name, r), frames, mode)
            thread[name] += thread_ms(ledger)
            if mode:
                card[name] += dk_card.frame_ms(dk_card.card_path_of(ledger))[1]
            if mode == 2:
                last_full = ledger
            time.sleep(BETWEEN_S)
        rates.append(rate(secs))
    print("%s: eye pairs a second, before and after each round: %s" % (tag, " ".join("%.1f" % x for x in rates)))
    print("the drawing thread, ms a frame:  off %.3f (n=%d)   lean %.3f   full %.3f   -> full stamps cost it %+.3f ms"
          % (mean(thread["off"]), len(thread["off"]), mean(thread["lean"]), mean(thread["full"]), mean(thread["full"]) - mean(thread["off"])))
    print("the card, ms a frame:            lean %.3f (n=%d, %.3f to %.3f)   full %.3f (n=%d, %.3f to %.3f)   -> full stamps cost it %+.3f ms"
          % (mean(card["lean"]), len(card["lean"]), min(card["lean"] or [0]), max(card["lean"] or [0]),
             mean(card["full"]), len(card["full"]), min(card["full"] or [0]), max(card["full"] or [0]), mean(card["full"]) - mean(card["lean"])))
    print()
    dk_card.cmd_kinds(last_full, ["--top", "16"])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv) or 0)
