"""dk_wheel.py -- open a weapon / power wheel with the pretend controllers, point at a slice, let go (DRK-021, 2026-12-01).

    python dk_wheel.py right <slice> <slices> [seconds open]   B held
    python dk_wheel.py powers <slice> <slices> [seconds open]  Y held
    python dk_wheel.py tapy                                     a quick Y (the Darkness out / in)
    python dk_wheel.py pass                                     free both controllers

<slice> -1 points at the middle (nothing lit). The head is the simulator's standing head looking along -Z (KNOWN.md);
since port b139 (DRK-086) the wheel opens round the hand whose button it is, and that hand is moved out toward the slice
once it is open (AT_HAND False = builds before: 0.45 m ahead of the head, the right controller low and to the right pointing
at the slice, 0.7 of the radius out). Slice 0 at the top, clockwise. Read wheel.* and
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
AT_HAND = True                   # the wheel round the hand (port b139 on)
OPEN_S = 0.40                    # the button held this long before the hand moves: B opens at 0.25 s, Y at 0.3 s
OUT = 0.6                        # moved out this share of the radius (the middle that lights nothing ends at 0.30)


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


def moved(hand, k, n, out=OUT):
    """where that hand is once it has moved toward slice k of n, in the wheel's own plane (vr_wheel_logic.cpp PlaceAtHand)"""
    if k < 0:
        return hand
    d = [hand[i] - HEAD[i] for i in range(3)]
    yaw, pitch = math.atan2(-d[0], -d[2]), math.atan2(d[1], math.hypot(d[0], d[2]))
    right = (math.cos(yaw), 0.0, -math.sin(yaw))
    up = (math.sin(yaw) * math.sin(pitch), math.cos(pitch), math.cos(yaw) * math.sin(pitch))
    a, r = k * 2 * math.pi / n, out * SIZE_M / 2
    return tuple(hand[i] + r * (math.sin(a) * right[i] + math.cos(a) * up[i]) for i in range(3))


def hold(secs, k, n, **buttons):
    """AT_HAND: the hand rests, and moves out to the slice once its wheel's button (b, l_y) has been held OPEN_S"""
    if AT_HAND and (buttons.get("b") or buttons.get("l_y")) and secs > OPEN_S and k >= 0:
        put(OPEN_S, HAND, LEFT, 0.0, 0.0, buttons)
        left = bool(buttons.get("l_y"))
        return put(secs - OPEN_S, HAND if left else moved(HAND, k, n), moved(LEFT, k, n) if left else LEFT, 0.0, 0.0, buttons)
    yaw, pitch = (0.0, 0.0) if AT_HAND else toward(HAND, target(k, n))
    put(secs, HAND, LEFT, yaw, pitch, buttons)


def put(secs, right_at, left_at, yaw, pitch, buttons):
    pr = I.pose_from_ypr(right_at, yaw, pitch)
    pl = I.pose_from_ypr(left_at, 0.0, 0.0)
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
    press = {"right": {"b": True}, "powers": {"l_y": True}}[what]
    hold(BEFORE_S, k, n)
    if what == "powers" and not AT_HAND:
        hold(Y_OPEN_S, -1, n, **press)   # open first, pointing at the middle
    hold(secs, k, n, **press)
    hold(0.6, k, n)                      # let go
    print(time.strftime("%H:%M:%S"), what, "slice", k, "of", n, "let go", flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
