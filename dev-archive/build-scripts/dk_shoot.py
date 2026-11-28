"""dk_shoot.py -- hold the two pretend controllers in view at a chosen angle and pull a trigger (2026-11-28, DRK-013).

    python dk_shoot.py <yaw degrees, + = to the right> <pitch degrees, + = up> [r|l|both|none] [shots] [--left-yaw N] [--down M]
    python dk_shoot.py pass          the controllers are free again (do this before closing the game)

The game must be running on the pretend headset with VR Bench on for it (dk_sim_drive.py does both). The right hand
is turned by the angles given; the left hand points straight ahead unless --left-yaw is given. --down M holds the
hands M metres below the eyes (0.6 = out of the picture, so the floor and walls can be seen). Each shot is the
trigger held TRIGGER_HOLD_S, then let go for TRIGGER_GAP_S. Read the result from the game's log ([SHOT] lines).
"""
import os, sys, time

VB = os.path.expanduser("~/github-backups/_lanes-next-wt/plugins/lanes/tools/vrbench")
sys.path.insert(0, VB)
import vb_input as I, vb_settings as S

HEAD_Y_M = 1.7            # the simulator's standing head height
HAND_DOWN_M = 0.12        # KNOWN.md: 12 cm below the eyes and 38 cm ahead puts both hands in view
HAND_AHEAD_M = 0.38
HAND_SIDE_M = 0.15        # each hand this far from the middle
TRIGGER_HOLD_S = 0.25
TRIGGER_GAP_S = 0.6
SETTLE_S = 0.5            # the hands are held in place this long before the first shot


DOWN = [HAND_DOWN_M]


def hold(yaw_r, pitch_r, yaw_l, trig_r=0.0, trig_l=0.0):
    y = HEAD_Y_M - DOWN[0]
    # OpenXR: a positive turn about "up" is to the LEFT, so "to the right" is minus
    pr = I.pose_from_ypr((HAND_SIDE_M, y, -HAND_AHEAD_M), -yaw_r, pitch_r)
    pl = I.pose_from_ypr((-HAND_SIDE_M, y, -HAND_AHEAD_M), -yaw_l, 0.0)
    inp = I.Input().mode(poses="set", buttons="set")
    inp.hand(S.HAND_RIGHT, grip=pr, aim=pr, trigger=trig_r)
    inp.hand(S.HAND_LEFT, grip=pl, aim=pl, trigger=trig_l)
    I.write(inp)


def main(argv):
    if argv and argv[0] == "pass":
        I.write(I.Input().mode(poses="pass", buttons="pass"))
        print("controllers free")
        return
    left_yaw = 0.0
    if "--left-yaw" in argv:
        k = argv.index("--left-yaw")
        left_yaw = float(argv[k + 1])
        argv = argv[:k] + argv[k + 2:]
    if "--down" in argv:
        k = argv.index("--down")
        DOWN[0] = float(argv[k + 1])
        argv = argv[:k] + argv[k + 2:]
    yaw, pitch = float(argv[0]), float(argv[1])
    which = argv[2] if len(argv) > 2 else "r"
    shots = int(argv[3]) if len(argv) > 3 else 1
    hold(yaw, pitch, left_yaw)
    time.sleep(SETTLE_S)
    if which == "none":
        print("held at", yaw, pitch)
        return
    for _ in range(shots):
        hold(yaw, pitch, left_yaw, 1.0 if which in ("r", "both") else 0.0, 1.0 if which in ("l", "both") else 0.0)
        time.sleep(TRIGGER_HOLD_S)
        hold(yaw, pitch, left_yaw)
        time.sleep(TRIGGER_GAP_S)
    print(time.strftime("%H:%M:%S"), "fired", shots, which, "at yaw", yaw, "pitch", pitch, flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
