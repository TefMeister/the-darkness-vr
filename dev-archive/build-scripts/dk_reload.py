"""dk_reload.py -- a hand reload with the pretend left hand (DRK-015, 2026-11-30).

    python dk_reload.py [push cm] [--trigger] [--pause S]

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
LOW_U = 8.0           # 2026-12-02: the point under the well the hand comes up from (out of the well's reach, 3.5)
APPROACH_U = 3.0      # ... and where it stops on the way up: inside the reach, the magazine half way in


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


def stage(what, pause_s, keep):
    """2026-12-02 (b063 run): say where the reload is and hold it there pause_s seconds (a picture)."""
    print(time.strftime("%H:%M:%S"), "stage:", what, flush=True)
    if pause_s > 0:
        keep(pause_s)


def main(argv):
    # 2026-12-02 (port b063): NO left trigger at the well by default (Tefa in the headset on b061: the magazine goes
    # half way in by itself, a small push seats it). --trigger = the old way (b054..b062: the hand closed first).
    # --pause S = hold S seconds at each stage (the magazine shown in front, at the well, home) for pictures.
    trig = 1.0 if "--trigger" in argv else 0.0
    pause_s = float(argv[argv.index("--pause") + 1]) if "--pause" in argv else 0.0
    nums = [a for i, a in enumerate(argv) if a.replace(".", "").isdigit() and (i == 0 or argv[i - 1] != "--pause")]
    cm = float(nums[0]) if nums else PUSH_CM
    hip_rel = H.SPOTS["lhip"]
    hip = (H.HEAD[0] + hip_rel[0], H.HEAD[1] + hip_rel[1], H.HEAD[2] - hip_rel[2])
    well = P.left_at(P.SPOTS["well"])
    show = (H.HEAD[0] + H.LEFT_REST[0], H.HEAD[1] + H.LEFT_REST[1], H.HEAD[2] - H.LEFT_REST[2])   # in front, left
    hold_world(hip, 0.0, 0.0, AT_HIP_S)
    hold_world(hip, 1.0, 0.0, AT_HIP_S)          # the left grip at the hip: a magazine
    if pause_s > 0:                              # shown in front first (the hip is out of view)
        for n in range(1, CARRY_STEPS + 1):
            t = n / CARRY_STEPS
            hold_world(tuple(hip[i] + (show[i] - hip[i]) * t for i in range(3)), 1.0, 0.0, CARRY_STEP_S)
        stage("the magazine in the left hand, in front", pause_s, lambda s: hold_world(show, 1.0, 0.0, s))
        start = show
    else:
        start = hip
    # 2026-12-02 (b063 run): the port takes the magazine's "half way" point where the hand FIRST reaches the well, and
    # counts the push from there. A hand coming down from above (the "in front" stage) docked high and ended low, so
    # the push never got home. So: back to the hip, to a point well under the well (out of reach), then up into it in
    # one step, stopping APPROACH_U under the spot: that first contact is "half way"; the push is measured from it.
    low = P.left_at(P.moved(P.SPOTS["well"], P.UP_ROW, -LOW_U))
    path = ([hip] if pause_s > 0 else []) + [low]
    for target in path:
        for n in range(1, CARRY_STEPS + 1):      # carried, grip held
            t = n / CARRY_STEPS
            hold_world(tuple(start[i] + (target[i] - start[i]) * t for i in range(3)), 1.0, 0.0, CARRY_STEP_S)
        start = target
    entry = P.moved(P.SPOTS["well"], P.UP_ROW, -APPROACH_U)
    P.hold(entry, 1.0, 0.0, P.DOCK_S)            # up into the well: docked, the magazine half way in
    stage("at the well, %s" % ("the hand closed" if trig else "no trigger"), pause_s,
          lambda s: P.hold(entry, 1.0, 0.0, s))
    if trig:
        P.hold(entry, 1.0, 1.0, P.CLOSE_S)       # the hand closes
    for n in range(1, P.SEAT_STEPS + 1):         # pushed up the handle
        P.hold(P.moved(entry, P.UP_ROW, cm / 100.0 * P.UNITS_PER_M * n / P.SEAT_STEPS), 1.0, trig, P.STEP_S)
    top = P.moved(entry, P.UP_ROW, cm / 100.0 * P.UNITS_PER_M)
    stage("pushed %.1f cm" % cm, pause_s, lambda s: P.hold(top, 1.0, trig, s))
    P.hold(top, 1.0, 0.0, P.LET_GO_S)
    P.hold(P.AWAY, 0.0, 0.0, P.AWAY_S)
    print(time.strftime("%H:%M:%S"), "reload done", flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
