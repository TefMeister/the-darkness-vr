"""dk_two.py -- hold a gun in both hands with the pretend controllers (DRK-024, 2026-12-03).

    python dk_two.py <right> <back> <up> [seconds] [--no-grip] [--fire] [--b]
    python dk_two.py pass

The right hand is held as dk_parts.py holds it (15 cm right, 12 cm below the eyes, 38 cm ahead, pitched up 60 degrees).
The left hand is put at <right> <back> <up> along the RIGHT controller's own rows as the port reads them for a gun
(vr_gun_parts.h: X = the gun's right, Y = along the barrel, + = BACK, F = the gun's up), in world units (39.37 a
metre), the left grip squeezed (it docks on the front grip; on a long gun the two-hand aim takes over). So
`dk_two.py 0 -12 -1.76` = 30 cm ahead along the barrel at the grip spot's height; a different <up> or <right> is the
left hand off the right controller's barrel line, which the two-hand aim follows. --fire pulls the right trigger
once half way through; --b presses the right hand's B (the magazine eject, DRK-025) half way through, with the left
hand where it was put (added 2026-12-07, DRK-027). Read two.active / two.frames / dock.zone through the bridge, the [TWO] / [DOCK] / [SHOT] lines
in the log. The controllers STAY where they were put (`pass` frees them).
"""
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_parts as P  # noqa: E402  (also puts VR Bench's folder on the path)
import vb_input as I, vb_settings as S  # noqa: E402

FIRE_HOLD_S = 0.15


def main(argv):
    if not argv:
        sys.exit(__doc__)
    if argv[0] == "pass":
        I.write(I.Input().mode(poses="pass", buttons="pass"))
        print("controllers free")
        return
    flags = [a for a in argv if a.startswith("--")]
    nums = [a for a in argv if not a.startswith("--")]
    local = tuple(float(v) for v in nums[:3])
    secs = float(nums[3]) if len(nums) > 3 else 3.0
    grip = 0.0 if "--no-grip" in flags else 1.0
    fire = "--fire" in flags
    press_b = "--b" in flags
    pr = I.pose_from_ypr(P.RIGHT, 0.0, P.PITCH_DEG)
    # the port's rows for the gun: dk_parts.left_at takes (X, Y = out of the top, F = pointing); the port's "back" is
    # the controller's Y and its "up" the controller's F (vr_gun_parts.h, 2026-11-30 late)
    pl = I.pose_from_ypr(P.left_at((local[0], local[1], local[2])), 0.0, P.PITCH_DEG)
    print(time.strftime("%H:%M:%S"), "left hand at right %.2f back %.2f up %.2f, grip %.0f, %.1f s" % (local + (grip, secs)), flush=True)
    t0 = time.time()
    fired = False
    b_pressed = False
    while True:
        now = time.time() - t0
        trig = 1.0 if fire and secs / 2 <= now < secs / 2 + FIRE_HOLD_S else 0.0
        if trig: fired = True
        b = 1.0 if press_b and secs / 2 <= now < secs / 2 + FIRE_HOLD_S else 0.0
        if b: b_pressed = True
        inp = I.Input().mode(poses="set", buttons="set")
        inp.hand(S.HAND_RIGHT, grip=pr, aim=pr, trigger=trig, b=b)
        inp.hand(S.HAND_LEFT, grip=pl, aim=pl, squeeze=grip, trigger=0.0)
        I.write(inp)
        if now >= secs:
            break
        time.sleep(P.REWRITE_S)
    print(time.strftime("%H:%M:%S"), "done", "(fired)" if fired else "", "(B pressed)" if b_pressed else "", flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
