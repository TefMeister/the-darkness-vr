"""dk_colour.py -- are the dark colours right? (F-585 / DRK-012, 2026-12-24: Jackie's black hair and coat came out green)

    python dk_place.py <test copy> NY3_Mansion <rtv|rov> <picture prefix> --at 3 --keep      first: the level, drawn one way
    python dk_colour.py <picture prefix>                                                     then this, about 1 min
    python dk_colour.py --files a.png b.png                                                  only measure pictures

The same moments each time: standing at the start; the journal open; then three seconds forward off the pier, and one
picture a second of the drowning film, which shows Jackie from outside in poor light. Per picture: of its dark points
(brightest channel 12 to 90 of 255), how many are clearly green, purple or red, and the mean of each channel. A black coat
gives near equal channels. The pictures come from the simulator (the game's own grab was black on 2026-12-24)."""
import os, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_own as D            # hands(), and the bridge and VR Bench on the path
import dk_dc as T            # frame(): the journal's button
import dk_journal as J         # top(): the commonest colours
import vb_sim
import numpy as np
from PIL import Image

DARK_LO, DARK_HI = 12, 90
TINT = 1.35                   # one channel this many times the next: a tint, not a grey
FILM_S = 6
ARRIVE_S = 20                 # the boat ride into NY3_Mansion plays first; no journal and no walking before it ends (2026-12-24)


def measure(path):
    im = np.asarray(Image.open(path).convert("RGB")).astype(float)
    if im.shape[1] > im.shape[0] * 1.6:
        im = im[:, : im.shape[1] // 2]
    top = im.max(axis=2)
    dark = im[(top >= DARK_LO) & (top <= DARK_HI)]
    share = len(dark) / float(im.shape[0] * im.shape[1])
    if len(dark) < 500:
        return "dark points %.0f %%: too few" % (share * 100)
    r, g, b = dark[:, 0] + 1, dark[:, 1] + 1, dark[:, 2] + 1
    green = np.mean(g > TINT * np.maximum(r, b)) * 100
    purple = np.mean((r > TINT * g) & (b > TINT * g)) * 100
    red = np.mean(r > TINT * np.maximum(g, b)) * 100
    return "dark points %3.0f %%: green %5.1f %%  purple %5.1f %%  red %5.1f %% | mean %.0f %.0f %.0f" % (share * 100, green, purple, red, *(dark.mean(axis=0)))


def shot(prefix, name):
    path = "%s-%s.png" % (prefix, name)
    vb_sim.screenshot(path, 2.0)
    print("%-10s %s | commonest %s" % (name, measure(path), J.top(path, 2)), flush=True)


def main(prefix):
    try:
        D.head(); D.hands(); time.sleep(ARRIVE_S)
        shot(prefix, "stand")
        T.frame(menu=True); time.sleep(T.TAP_S); T.frame(); time.sleep(T.JOURNAL_S)
        shot(prefix, "journal")
        T.frame(b=True); time.sleep(T.B_HELD_S); T.frame(); time.sleep(1.0)
        D.hands(stick=(0.0, 1.0)); time.sleep(3.0); D.hands()
        for n in range(FILM_S):
            shot(prefix, "film%02d" % n)
            time.sleep(0.8)
    finally:
        D.I.write(D.I.Input().mode(poses="pass", buttons="pass"))


if __name__ == "__main__":
    if len(sys.argv) > 2 and sys.argv[1] == "--files":
        for f in sys.argv[2:]:
            print("%-28s %s" % (os.path.basename(f), measure(f)))
    elif len(sys.argv) == 2:
        main(sys.argv[1])
    else:
        sys.exit(__doc__)
