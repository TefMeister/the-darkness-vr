"""dk_foveate_run.py -- one way of shading measured in a running level: the outer part coarser, or not (DRK-103).

    python dk_foveate_run.py <ledger path> <tag> <0|1> [--set name=value ...] [--shot <picture>] [--rounds 2]

The game stands in a level on the pretend headset, started with DK_PASS_LEDGER=<ledger path> on a drawing layer that
has SDK patches 26 and 27. This sets layer.foveate to 0 or 1 (and any other live value given with --set, e.g.
--set layer.fov_r1=0.6), waits for the picture to settle, saves the game's window as a picture when asked, and hands
over to dk_card_run.py, which records the card's time per pass and the rate. Run it once per way, in turns
(off, on, off ...): the frames differ by more than a small saving, so one reading of each proves nothing.
The switch is left as it was set: the caller ends on 0.
"""
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_kick as K  # noqa: E402

SWITCH = "layer.foveate"
SETTLE_S = 2.0      # a new rate picture is made and a few frames are drawn with it
ROUNDS = 2          # dk_card_run.py's rounds per way


def main(argv):
    if len(argv) < 4 or argv[3] not in ("0", "1"):
        sys.exit(__doc__)
    path, tag, on = argv[1], argv[2], argv[3]
    rounds = argv[argv.index("--rounds") + 1] if "--rounds" in argv else str(ROUNDS)
    shot = argv[argv.index("--shot") + 1] if "--shot" in argv else ""
    sets = [argv[i + 1] for i, word in enumerate(argv) if word == "--set"]
    for pair in sets:
        name, value = pair.split("=", 1)
        K.put(name, value)
    K.put(SWITCH, on)
    K.hang_up()                      # the bridge serves one caller at a time: dk_card_run.py needs the line
    time.sleep(SETTLE_S)
    if shot:
        import dk_try
        dk_try.take_shot(shot)
        print("picture:", shot)
    print("%s = %s%s" % (SWITCH, on, "".join("  " + pair for pair in sets)), flush=True)
    return subprocess.run([sys.executable, os.path.join(HERE, "dk_card_run.py"), path, tag, "--rounds", rounds]).returncode


if __name__ == "__main__":
    sys.exit(main(sys.argv) or 0)
