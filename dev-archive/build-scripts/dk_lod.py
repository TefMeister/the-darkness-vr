"""dk_lod.py -- do the game's own drawing settings (sv_wlod_...) change the draws and the frame rate? (DRK-073, idea 2, 2026-12-28)

    python dk_lod.py <test build folder>

The game must have been started with DK_DEVMENU_GAME_CMD=<the console lines>, DK_DEVMENU=1 (dk_place.py sets it) and
DK_PASS_LEDGER=<ledger path>, and stand in a level on the pretend headset. Measures eye pairs a second and takes one ledger, types the
lines through the pause menu (dk_god.py's way), closes the menu, and measures again, twice, some seconds apart. Testing only."""
import datetime as dt
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_kick as K  # noqa: E402
import dk_passes as P  # noqa: E402
import dk_place as D  # noqa: E402

WINDOW_S, WINDOWS = 5.0, 3
MENU_S = 1.5


def rate():
    out = []
    for _ in range(WINDOWS):
        n0, t0 = K.num("fingers.frames"), time.perf_counter()
        time.sleep(WINDOW_S)
        out.append((K.num("fingers.frames") - n0) / 2 / (time.perf_counter() - t0))
    return out


def ledger(tag):
    path = os.environ.get("DK_PASS_LEDGER", "")
    if not path:
        return ""
    r = subprocess.run([sys.executable, os.path.join(HERE, "dk_passes.py"), "arm", path, "--frames", "4", "--tag", tag, "--wait", "30"], capture_output=True, text=True)
    for word in r.stdout.split():
        if os.path.isfile(word):
            frames = P.load(word)
            frames = frames[1] if isinstance(frames, tuple) and isinstance(frames[1], list) else frames[0] if isinstance(frames, tuple) else frames
            return " ; ".join("eye %d %d draws %.1f ms" % (f.eye, sum(getattr(x, "draws", 0) or 0 for x in f.recs), f.ms) for f in frames[:4])
    return (r.stdout + r.stderr).strip()[-200:]


def show(tag):
    r = rate()
    print("%-7s %s pairs a second | %s" % (tag, " ".join("%.1f" % x for x in r), ledger(tag)), flush=True)


def typed(folder):
    door = D.doorway(folder)
    for _ in range(4):
        began = dt.datetime.now()
        D.press("menu")
        time.sleep(MENU_S)
        D.press(door[0], hand=door[1])
        time.sleep(MENU_S)
        if D.log_has(folder, began, "[DEVMENU] cheat"):
            return True
        D.press("menu")
        time.sleep(MENU_S)
    return False


if __name__ == "__main__":
    K.in_level(60)
    show("before")
    K.hang_up()
    print("typed:", typed(sys.argv[1]), "|", os.environ.get("DK_DEVMENU_GAME_CMD"), flush=True)
    time.sleep(2)
    print("in the level:", K.in_level(20), flush=True)
    show("after")
    show("later")
