"""dk_touch.py -- put the pretend hands where they should bump into Jackie's body, each other or the gun (2026-12-02).

    python dk_touch.py <case> [seconds]
    python dk_touch.py pass

Cases (the right hand held as dk_parts.py holds it: 15 cm right, 12 cm below the eyes, 38 cm ahead, pitched up 60):
    gun      the left hand on top of the barrel, a little ahead of the right hand   -> touch.by_gun
    hand     the left hand right on the right hand                                  -> touch.by_hand
    chest    the left hand 35 cm below the eyes, 5 cm ahead (in the chest)          -> touch.by_chest
    face     the left hand 3 cm in front of the eyes                                 -> touch.by_head
    rface    the RIGHT hand 3 cm in front of the eyes, the left hand away            -> touch.by_head, touch.right_push
    open     both hands in the open (the control: nothing should touch)
    at R U F the left hand R m right, U m up, F m ahead of the eyes (e.g. at a Darkness head: heads.near0 / near1)
The left grip is never squeezed (no dock). Read touch.* through the bridge and the [TOUCH] lines in the game's log.
The controllers STAY where they were put (`pass` frees them: do it before closing the game).
"""
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_parts as P  # noqa: E402  (also puts VR Bench's folder on the path)
import vb_input as I, vb_settings as S  # noqa: E402

HEAD = (0.0, P.HEAD_Y_M, 0.0)
LEFT_AWAY = (-0.25, P.HEAD_Y_M - 0.20, -0.30)


def world(rel):
    """right, up, forward from the head (metres) -> the simulator's room (x right, y up, -z forward)"""
    return (HEAD[0] + rel[0], HEAD[1] + rel[1], HEAD[2] - rel[2])


def hold(right_pt, left_pt, secs):
    pr = I.pose_from_ypr(right_pt, 0.0, P.PITCH_DEG)
    pl = I.pose_from_ypr(left_pt, 0.0, P.PITCH_DEG)
    end = time.time() + secs
    while True:
        inp = I.Input().mode(poses="set", buttons="set")
        inp.hand(S.HAND_RIGHT, grip=pr, aim=pr)
        inp.hand(S.HAND_LEFT, grip=pl, aim=pl, squeeze=0.0, trigger=0.0)
        I.write(inp)
        if time.time() >= end:
            break
        time.sleep(P.REWRITE_S)


def main(argv):
    if not argv:
        sys.exit(__doc__)
    what = argv[0]
    if what == "pass":
        I.write(I.Input().mode(poses="pass", buttons="pass"))
        print("controllers free")
        return
    right = P.RIGHT
    if what == "at":  # 2026-12-02: at <right> <up> <forward> metres from the eyes [seconds]: the left hand anywhere
        rel = tuple(float(v) for v in argv[1:4])
        secs = float(argv[4]) if len(argv) > 4 else 3.0
        print(time.strftime("%H:%M:%S"), "left hand at", rel, "held %.1f s" % secs, flush=True)
        hold(right, world(rel), secs)
        print(time.strftime("%H:%M:%S"), "at done", flush=True)
        return
    secs = float(argv[1]) if len(argv) > 1 else 3.0
    cases = {
        "gun": (right, P.left_at((0.0, -3.0, 2.4))),      # along the right controller: 3 units ahead, on the barrel
        "hand": (right, P.left_at((0.0, 0.0, 0.0))),
        "chest": (right, world((-0.02, -0.35, 0.05))),
        "face": (right, world((0.0, -0.01, 0.03))),
        "rface": (world((0.01, -0.01, 0.03)), world((-0.25, -0.20, 0.30))),
        "open": (right, world((-0.15, -0.12, 0.38))),
    }
    if what not in cases:
        sys.exit("unknown case: " + what)
    r, l = cases[what]
    print(time.strftime("%H:%M:%S"), what, "held %.1f s" % secs, flush=True)
    hold(r, l, secs)
    print(time.strftime("%H:%M:%S"), what, "done", flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
