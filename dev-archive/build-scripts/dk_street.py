"""dk_street.py -- from the start of NY1_Chinatown into the open street, the heaviest place known (2027-01-01).

    python dk_street.py <test build folder> [<picture to save when there>]

The recipe of KNOWN.md (2026-12-31, 2027-01-01), done by hand twice before it became this: the level is live at the
foot of the station stairs (dk_place.py ... NY1_Chinatown rtv ... --keep, with DK_DEVMENU_GAME_CMD set to the
no-damage cheat); the cheat goes in through the pause menu (dk_god.py), a wait, then the left stick forward for five
seconds. The picture is the game's window: look at it before calling the place the street (a rolled-down shutter on
the left, a lit shop front ahead).
"""
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_own  # noqa: E402

AFTER_CHEAT_S = 2.5   # sooner and the walk does not happen (KNOWN.md 2026-12-31)
WALK_S = 5.0          # forward from the stairs to the shutter
SETTLE_S = 1.5        # the last steps die away


def main(argv):
    if not argv:
        sys.exit(__doc__)
    folder = argv[0]
    if subprocess.run([sys.executable, os.path.join(HERE, "dk_god.py"), folder]).returncode != 0:
        print("NOT in the street: the no-damage cheat did not go in")
        return 1
    time.sleep(AFTER_CHEAT_S)
    dk_own.hands(stick=(0, 1))
    time.sleep(WALK_S)
    dk_own.hands(stick=(0, 0))
    time.sleep(SETTLE_S)
    if len(argv) > 1:
        import dk_try
        dk_try.take_shot(argv[1])
        print("picture:", argv[1])
    print("walked %.0f s forward from the start" % WALK_S)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
