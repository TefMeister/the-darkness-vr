"""dk_wheel.py -- open a weapon / power wheel with the pretend controllers, point at a slice, let go (DRK-021, 2026-12-01).

    python dk_wheel.py right <slice> <slices> [seconds open]   right stick clicked in and held
    python dk_wheel.py left  <slice> <slices> [seconds open]   left stick clicked in and held
    python dk_wheel.py powers <slice> <slices> [seconds open]  Y held
    python dk_wheel.py tapy                                     a quick Y (the Darkness out / in)
    python dk_wheel.py pass                                     free both controllers

<slice> -1 points at the middle (nothing lit). The head is the simulator's standing head looking along -Z (KNOWN.md);
the wheel hangs where vr_wheel_logic.h puts it (0.45 m ahead, 0.34 m wide), and the right controller is held low and to
the right, pointing at the middle of the slice, 0.7 of the radius out (slice 0 at the top, clockwise). Read wheel.* and
holster.* through the bridge and the [WHEEL] / [HOLSTER] lines in the game's log. The controllers STAY where they were
put (`pass` frees them: do it before closing the game).
"""
import math, os, sys, time

VB = os.path.expanduser("~/github-backups/_lanes-next-wt/plugins/lanes/tools/vrbench")
sys.path.insert(0, VB)
import vb_input as I, vb_settings as S

HEAD = (0.0, 1.7, 0.0)
DIST_M, SIZE_M = 0.45, 0.34      # vr_wheel_logic.h
HAND = (0.15, 1.45, -0.20)       # the right controller, low and to the right
LEFT = (-0.20, 1.30, -0.20)      # the left controller, out of the way
REWRITE_S = 0.05
BEFORE_S = 0.5                   # the hand pointing before the button
Y_OPEN_S = 0.45                  # Y held this long before the wheel counts as open (0.3 s + a margin)
TAP_S = 0.12


def toward(src, dst):
    d = [dst[i] - src[i] for i in range(3)]
    n = math.sqrt(sum(v * v for v in d))
    return math.degrees(math.atan2(-d[0], -d[2])), math.degrees(math.asin(d[1] / n))


def target(k, n):
    if k < 0:
        return (HEAD[0], HEAD[1], HEAD[2] - DIST_M)
    a = k * 2 * math.pi / n
    r = 0.7 * SIZE_M / 2
    return (HEAD[0] + math.sin(a) * r, HEAD[1] + math.cos(a) * r, HEAD[2] - DIST_M)


def hold(secs, k, n, **buttons):
    yaw, pitch = toward(HAND, target(k, n))
    pr = I.pose_from_ypr(HAND, yaw, pitch)
    pl = I.pose_from_ypr(LEFT, 0.0, 0.0)
    left = {kk: v for kk, v in buttons.items() if kk.startswith("l_")}
    right = {kk: v for kk, v in buttons.items() if not kk.startswith("l_")}
    end = time.time() + secs
    while True:
        inp = I.Input().mode(poses="set", buttons="set")
        inp.hand(S.HAND_RIGHT, grip=pr, aim=pr, **right)
        inp.hand(S.HAND_LEFT, grip=pl, aim=pl, **{kk[2:]: v for kk, v in left.items()})
        I.write(inp)
        if time.time() >= end:
            break
        time.sleep(REWRITE_S)


def main(argv):
    if not argv:
        sys.exit(__doc__)
    what = argv[0]
    if what == "pass":
        I.write(I.Input().mode(poses="pass", buttons="pass"))
        print("controllers free")
        return
    if what == "tapy":
        hold(BEFORE_S, -1, 1)
        hold(TAP_S, -1, 1, l_y=True)
        hold(0.5, -1, 1)
        print(time.strftime("%H:%M:%S"), "Y tapped", flush=True)
        return
    k, n = int(argv[1]), int(argv[2])
    secs = float(argv[3]) if len(argv) > 3 else 1.5
    press = {"right": {"stick_click": True}, "left": {"l_stick_click": True}, "powers": {"l_y": True}}[what]
    hold(BEFORE_S, k, n)
    if what == "powers":
        hold(Y_OPEN_S, -1, n, **press)   # open first, pointing at the middle
    hold(secs, k, n, **press)
    hold(0.6, k, n)                      # let go
    print(time.strftime("%H:%M:%S"), what, "slice", k, "of", n, "let go", flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
