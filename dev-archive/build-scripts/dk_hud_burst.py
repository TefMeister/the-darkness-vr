"""dk_hud_burst.py -- catch the HUD: run one event, then grab a burst of pictures (DRK-020, 2026-11-30).

    python dk_hud_burst.py <out prefix> <event> [seconds]

<event>: "shoot N" (dk_shoot.py, N shots), "want N" (the bridge's holster.want = N: switch to weapon number N),
"none". For [seconds] (default 3) it grabs, as fast as it can, the bridge's own picture (both eyes, quarter size) and
the game's window (PrintWindow); it keeps the grab of each kind with the most near-white pixels in the bottom third
(the HUD's text and icons are white) and saves them as <prefix>-eyes.png / <prefix>-window.png, printing the scores.
The prefix must be outside every repo (the pictures are game content).
"""
import os, re, subprocess, sys, time

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.expanduser("~/github-backups/mcp-game-bridge-cubed/server"))
import bridge_client as B
import winshot

WHITE = 215          # a pixel counts as HUD-white when all three channels are above this
SHOT_SCALE = "0.25"
BOTTOM_SHARE = 1.0 / 3.0


def white_bottom(a):
    h = a.shape[0]
    band = a[int(h * (1.0 - BOTTOM_SHARE)):, :, :3]
    return int((band.min(axis=2) > WHITE).sum())


def eyes(b):
    r = b.request("shot " + SHOT_SCALE)
    if not r.blobs:
        return None
    data, meta = r.blobs[0]
    w, h, st = int(meta["w"]), int(meta["h"]), int(meta.get("stride", int(meta["w"]) * 4))
    return np.frombuffer(data, dtype=np.uint8).reshape(h, st // 4, 4)[:, :w, 2::-1].copy()


def main(argv):
    prefix, event = argv[0], argv[1]
    secs = float(argv[3]) if len(argv) > 3 else (float(argv[2]) if len(argv) > 2 and not argv[2].isdigit() else 3.0)
    b = B.Bridge(B.resolve("darknessrecomp.exe"))
    info = " ".join(b.request("info").lines)
    hwnd = int(re.search(r"hwnd=(0x[0-9A-Fa-f]+)", info).group(1), 16)
    proc = None
    if event == "shoot":
        proc = subprocess.Popen([sys.executable, os.path.join(HERE, "dk_shoot.py"), "0", "0", "r", argv[2]])
    elif event == "want":
        b.request("set holster.want " + argv[2])
    best = {"eyes": (-1, None), "window": (-1, None)}
    end = time.time() + secs
    n = 0
    while time.time() < end:
        e = eyes(b)
        if e is not None:
            s = white_bottom(e)
            if s > best["eyes"][0]:
                best["eyes"] = (s, e)
        w = winshot.grab(hwnd)
        s = white_bottom(w)
        if s > best["window"][0]:
            best["window"] = (s, w)
        n += 1
    if proc:
        proc.wait()
    for k, (s, a) in best.items():
        if a is not None:
            Image.fromarray(a).save(prefix + "-" + k + ".png")
        print(k, "best white-bottom score", s)
    print("grabs", n)


if __name__ == "__main__":
    main(sys.argv[1:])
