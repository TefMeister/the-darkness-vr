"""dk_snake.py -- hold sticks / buttons of the pretend controllers for a while (DRK-019 snake ride test, 2026-11-28).

  python dk_snake.py hold <seconds> [lx ly] [rx ry] [--lt V] [--rt V] [--y]
     holds the left stick at (lx, ly) and the right stick at (rx, ry) for <seconds>, optional left / right trigger
     value and the left Y button; then lets everything go (sticks centred, buttons up, poses passed through).
"""
import os, sys, time
sys.path.insert(0, os.path.expanduser("~/github-backups/_lanes-next-wt/plugins/lanes/tools/vrbench"))
import vb_input as I, vb_settings as S

REWRITE_S = 0.1   # the input file is written again this often, so VR Bench never takes it as one stale file


def put(l, r, lt, rt, y):
    inp = I.Input().mode(poses="pass", buttons="set")
    inp.hand(S.HAND_LEFT, stick=l, trigger=lt, y=y)
    inp.hand(S.HAND_RIGHT, stick=r, trigger=rt)
    I.write(inp)


def main(a):
    if not a or a[0] != "hold":
        sys.exit(__doc__)
    lt = rt = 0.0
    y = False
    if "--lt" in a:
        k = a.index("--lt"); lt = float(a[k + 1]); a = a[:k] + a[k + 2:]
    if "--rt" in a:
        k = a.index("--rt"); rt = float(a[k + 1]); a = a[:k] + a[k + 2:]
    if "--y" in a:
        a.remove("--y"); y = True
    secs = float(a[1])
    nums = [float(v) for v in a[2:]] + [0.0] * 4
    l, r = nums[0:2], nums[2:4]
    end = time.time() + secs
    while time.time() < end:          # re-written so it is not taken as one stale file
        put(l, r, lt, rt, y)
        time.sleep(REWRITE_S)
    put([0.0, 0.0], [0.0, 0.0], 0.0, 0.0, False)
    print(time.strftime("%H:%M:%S"), "held", secs, "s left", l, "right", r, "lt", lt, "rt", rt, "y", y, flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
