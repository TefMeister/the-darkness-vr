"""dk_dock.py -- hold the two pretend controllers for the left-hand dock test (DRK-004, 2026-11-29).

    python dk_dock.py <right x> <right yaw> <left x> <squeeze 0|1> [seconds] [--lt]
    python dk_dock.py pass

The right hand is held at <right x> metres from the middle (0.15 = dk_shoot.py's place), turned <right yaw> degrees
(+ = to the right) and pitched up PITCH_DEG so the pistol shows; the left hand at <left x> metres, pointing straight
ahead, with its grip squeezed or not. Held for [seconds] (default 2), re-written every REWRITE_S; the controllers
STAY where they were put when the script ends (dk_dock.py pass frees them: do it before closing the game).
--lt also pulls the left trigger for the whole hold (left grip + left trigger = the old "fire the left gun").
Read dock.docked / dock.dist through the bridge and the [DOCK] lines in the game's log.
"""
import os, sys, time

VB = os.path.expanduser("~/github-backups/_lanes-next-wt/plugins/lanes/tools/vrbench")
sys.path.insert(0, VB)
import vb_input as I, vb_settings as S

HEAD_Y_M = 1.7            # the simulator's standing head height
HAND_DOWN_M = 0.12        # KNOWN.md: 12 cm below the eyes and 38 cm ahead puts both hands in view
HAND_AHEAD_M = 0.38
PITCH_DEG = 60.0          # a pretend controller held level points the pistol at the floor (KNOWN.md 2026-11-28)
REWRITE_S = 0.1           # the input file is written again this often, so VR Bench never takes it as one stale file
HOLD_S = 2.0


def put(rx, ryaw, lx, squeeze, lt):
    y = HEAD_Y_M - HAND_DOWN_M
    # OpenXR: a positive turn about "up" is to the LEFT, so "to the right" is minus
    pr = I.pose_from_ypr((rx, y, -HAND_AHEAD_M), -ryaw, PITCH_DEG)
    pl = I.pose_from_ypr((lx, y, -HAND_AHEAD_M), 0.0, PITCH_DEG)
    inp = I.Input().mode(poses="set", buttons="set")
    inp.hand(S.HAND_RIGHT, grip=pr, aim=pr)
    inp.hand(S.HAND_LEFT, grip=pl, aim=pl, squeeze=squeeze, trigger=lt)
    I.write(inp)


def main(argv):
    if argv and argv[0] == "pass":
        I.write(I.Input().mode(poses="pass", buttons="pass"))
        print("controllers free")
        return
    lt = 0.0
    if "--lt" in argv:
        argv.remove("--lt")
        lt = 1.0
    rx, ryaw, lx, squeeze = float(argv[0]), float(argv[1]), float(argv[2]), float(argv[3])
    secs = float(argv[4]) if len(argv) > 4 else HOLD_S
    end = time.time() + secs
    while time.time() < end:
        put(rx, ryaw, lx, squeeze, lt)
        time.sleep(REWRITE_S)
    print(time.strftime("%H:%M:%S"), "held: right x", rx, "yaw", ryaw, "| left x", lx, "squeeze", squeeze, "lt", lt, flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
