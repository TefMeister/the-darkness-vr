"""dk_reload.py -- a hand reload with the pretend left hand (DRK-015, 2026-11-30).

    python dk_reload.py [push cm]

The right hand held as dk_parts.py holds it. The left hand goes to the left hip (dk_holster.py's spot), squeezes its
grip there (a magazine, when a spare gun is carried), keeps the grip squeezed while it moves under the gun into the
magazine well (dk_parts.py's spot), pulls its trigger (the hand closes), pushes up the handle by [push cm] (default 3),
lets go of trigger and grip, and moves away. Read reload.* through the bridge and the [RELOAD] / [DOCK] lines in the
game's log; then `dk_parts.py rack` for the rack when one is due. The controllers STAY where they were put
(`dk_parts.py pass` frees them).
"""
import os, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_holster as H
import dk_parts as P
import vb_input as I, vb_settings as S

AT_HIP_S = 0.6        # the left hand at the hip, grip open, then squeezed this long each
CARRY_STEPS = 8       # the move from the hip to the well, grip held
CARRY_STEP_S = 0.08
PUSH_CM = 3.0


def hold_world(left_world, squeeze, trigger, secs):
    pr = I.pose_from_ypr(P.RIGHT, 0.0, P.PITCH_DEG)
    pl = I.pose_from_ypr(left_world, 0.0, P.PITCH_DEG)
    end = time.time() + secs
    while True:
        inp = I.Input().mode(poses="set", buttons="set")
        inp.hand(S.HAND_RIGHT, grip=pr, aim=pr)
        inp.hand(S.HAND_LEFT, grip=pl, aim=pl, squeeze=squeeze, trigger=trigger)
        I.write(inp)
        if time.time() >= end:
            break
        time.sleep(P.REWRITE_S)


def main(argv):
    cm = float(argv[0]) if argv else PUSH_CM
    hip_rel = H.SPOTS["lhip"]
    hip = (H.HEAD[0] + hip_rel[0], H.HEAD[1] + hip_rel[1], H.HEAD[2] - hip_rel[2])
    well = P.left_at(P.SPOTS["well"])
    hold_world(hip, 0.0, 0.0, AT_HIP_S)
    hold_world(hip, 1.0, 0.0, AT_HIP_S)          # the left grip at the hip: a magazine
    for n in range(1, CARRY_STEPS + 1):          # carried to the well, grip held
        t = n / CARRY_STEPS
        hold_world(tuple(hip[i] + (well[i] - hip[i]) * t for i in range(3)), 1.0, 0.0, CARRY_STEP_S)
    P.hold(P.SPOTS["well"], 1.0, 0.0, P.DOCK_S)  # docked in the well
    P.hold(P.SPOTS["well"], 1.0, 1.0, P.CLOSE_S) # the hand closes
    for n in range(1, P.SEAT_STEPS + 1):         # pushed up the handle
        P.hold(P.moved(P.SPOTS["well"], P.UP_ROW, cm / 100.0 * P.UNITS_PER_M * n / P.SEAT_STEPS), 1.0, 1.0, P.STEP_S)
    P.hold(P.moved(P.SPOTS["well"], P.UP_ROW, cm / 100.0 * P.UNITS_PER_M), 1.0, 0.0, P.LET_GO_S)
    P.hold(P.AWAY, 0.0, 0.0, P.AWAY_S)
    print(time.strftime("%H:%M:%S"), "reload done", flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
