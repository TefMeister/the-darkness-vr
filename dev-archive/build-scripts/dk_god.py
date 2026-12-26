"""dk_god.py -- the game's own no-damage cheat, switched on in a running level on the pretend headset (2026-12-26).

    python dk_god.py <test build folder>

Why: OW1_Trench kills a player who stands still (KNOWN.md, 2026-12-24), and a dead Jackie holds no gun: a gun test there
read nonsense. The game must have been started with DK_DEVMENU=1 and
    DK_DEVMENU_GAME_CMD=cmd_forced(godmode); cg_clearmenus()
(dk_place.py passes the environment on). This opens the pause menu (the menu button), presses the doorway button there, and
looks for a new [DEVMENU] line in the log. Testing only.
"""
import datetime as dt, os, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_place as D

TRIES = 3
MENU_S = 2.5


def main(argv):
    if not argv:
        sys.exit(__doc__)
    folder = argv[0]
    door = D.doorway(folder)
    for k in range(TRIES):
        began = dt.datetime.now()
        D.press("menu")
        time.sleep(MENU_S)
        D.press(door[0], hand=door[1])
        time.sleep(MENU_S)
        if D.log_has(folder, began, "[DEVMENU] cheat"):
            print("no-damage cheat: asked for (a [DEVMENU] line in the log)")
            return 0
        D.press("menu")          # the pause menu shut again before the next try
        time.sleep(MENU_S)
    print("no-damage cheat: NOT taken (no [DEVMENU] line)")
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
