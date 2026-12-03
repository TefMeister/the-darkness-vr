"""dk_parts.py -- work the pistol's slide and magazine well with the pretend left hand (DRK-015, 2026-11-30).

    python dk_parts.py rack [pull cm]      dock on the slide, close the hand, pull back, let go (one rack expected)
    python dk_parts.py seat [push cm]      dock on the well, close the hand, push up the handle (one magazine in)
    python dk_parts.py grip                dock on the front grip for 2 s (the old dock)
    python dk_parts.py pass                free both controllers
    python dk_parts.py catch [pull cm]     DRK-025: dock on the well (LG held), the right B, the magazine half out in the palm;
                                           pull down [pull cm] (default 6), then back up and push it home
    python dk_parts.py eject grip|free     DRK-025: B with the left hand docked on the front grip / with no LG (it falls)
    --hold S                               rack/seat: stay at the full pull/push S seconds before letting go (a picture)

The right hand is held as dk_dock.py holds it (0.15 m right, 12 cm below the eyes, 38 cm ahead, pitched up 60 degrees so
the pistol shows). The left hand is put at a spot given along the RIGHT controller's own axes (X right, Y up out of its
top, F pointing), in the port's world units (39.37 a metre, vr_gun_parts.h): the same numbers as slide.* / well.* /
dock.* through the bridge, so a spot moved there is passed with --spot x,y,f. Read dock.zone, dock.closed,
slide.back, slide.racks, well.seats through the bridge and the [DOCK] lines in the game's log. The controllers STAY
where they were put (`pass` frees them: do it before closing the game).
"""
import math, os, sys, time

VB = os.path.expanduser("~/github-backups/_lanes-next-wt/plugins/lanes/tools/vrbench")
sys.path.insert(0, VB)
import vb_input as I, vb_settings as S

HEAD_Y_M = 1.7
RIGHT = (0.15, HEAD_Y_M - 0.12, -0.38)
PITCH_DEG = 60.0
UNITS_PER_M = 39.37
# vr_gun_parts.h, as the port's rows X, Y, F = the gun's right, back along the barrel, up (2026-11-30 late)
SPOTS = {"grip": (-0.02, -2.57, -1.76), "slide": (0.0, 0.8, 2.8), "well": (0.0, 0.8, -4.5)}
BACK_ROW, UP_ROW = 1, 2
REWRITE_S = 0.05
COME_IN_S = 0.6           # the hand held at the spot, grip open, before the squeeze
DOCK_S = 0.6              # the grip squeezed: docks
CLOSE_S = 0.4             # the trigger pulled: the hand closes
STEP_S = 0.08             # each step of a pull or a push
LET_GO_S = 0.4            # the trigger let go at the end
GRIP_HOLD_S = 2.0         # "grip": how long it stays docked
RACK_STEPS, SEAT_STEPS = 10, 6
RACK_CM, SEAT_CM = 5.0, 3.0   # default pull and push
AWAY = (-6.0, 0.0, -8.0)  # where the hand goes after: left of and behind the gun (world units along the right controller)
AWAY_S = 0.5
B_PRESS_S = 0.2           # 2026-12-03: the right B tapped (DRK-025, the magazine eject)
EJECT_WAIT_S = 1.0        # after B: the 0.35 s drop or the catch shows
CATCH_PULL_CM = 6.0       # the pull down out of the well (the port lets go at 2 units, about 5 cm)
LOW_OUT_U = 8.0           # below the well, out of its reach (3.5), before coming back up (as dk_reload.py's LOW_U)


def axes():
    p = math.radians(PITCH_DEG)
    x = (1.0, 0.0, 0.0)
    f = (0.0, math.sin(p), -math.cos(p))      # pointing: forward (-Z) tipped up
    y = (0.0, math.cos(p), math.sin(p))       # out of its top
    return x, y, f


def left_at(local):
    x, y, f = axes()
    return tuple(RIGHT[i] + (local[0] * x[i] + local[1] * y[i] + local[2] * f[i]) / UNITS_PER_M for i in range(3))


def hold(local, squeeze, trigger, secs, b=False):
    pr = I.pose_from_ypr(RIGHT, 0.0, PITCH_DEG)
    pl = I.pose_from_ypr(left_at(local), 0.0, PITCH_DEG)
    end = time.time() + secs
    while True:
        inp = I.Input().mode(poses="set", buttons="set")
        inp.hand(S.HAND_RIGHT, grip=pr, aim=pr, b=b)
        inp.hand(S.HAND_LEFT, grip=pl, aim=pl, squeeze=squeeze, trigger=trigger)
        I.write(inp)
        if time.time() >= end:
            break
        time.sleep(REWRITE_S)


def moved(local, axis, units):
    out = list(local)
    out[axis] += units
    return tuple(out)


def main(argv):
    if not argv:
        sys.exit(__doc__)
    what = argv[0]
    if what == "pass":
        I.write(I.Input().mode(poses="pass", buttons="pass"))
        print("controllers free")
        return
    if what == "eject":   # 2026-12-03 (DRK-025): B with the left hand on the front grip (LG held) or free (no LG)
        on_grip = len(argv) > 1 and argv[1] == "grip"
        spot = SPOTS["grip"] if on_grip else AWAY
        hold(spot, 0.0, 0.0, COME_IN_S)
        hold(spot, 1.0 if on_grip else 0.0, 0.0, DOCK_S)
        hold(spot, 1.0 if on_grip else 0.0, 0.0, B_PRESS_S, b=True)
        hold(spot, 1.0 if on_grip else 0.0, 0.0, EJECT_WAIT_S)
        hold(AWAY, 0.0, 0.0, AWAY_S)
        print(time.strftime("%H:%M:%S"), "eject", "with LG on the front grip" if on_grip else "with no LG", "done", flush=True)
        return
    spot = SPOTS["slide" if what == "rack" else "well" if what in ("seat", "catch") else "grip"]
    if "--spot" in argv:
        spot = tuple(float(v) for v in argv[argv.index("--spot") + 1].split(","))
    held_s = 0.0   # 2026-12-02: --hold S keeps the hand at the full pull/push for S seconds (a picture mid-rack)
    if "--hold" in argv:
        held_s = float(argv[argv.index("--hold") + 1])
    nums = [a for i, a in enumerate(argv[1:], 1) if a.replace(".", "").isdigit() and argv[i - 1] not in ("--hold", "--spot")]
    hold(spot, 0.0, 0.0, COME_IN_S)           # come in open
    hold(spot, 1.0, 0.0, DOCK_S)              # left grip: dock
    if what == "grip":
        hold(spot, 1.0, 0.0, GRIP_HOLD_S)
    elif what == "catch":   # 2026-12-03 (DRK-025): LG held at the well, B: the magazine half out in the palm
        pull = float(nums[0]) if nums else CATCH_PULL_CM
        hold(spot, 1.0, 0.0, B_PRESS_S, b=True)
        print(time.strftime("%H:%M:%S"), "catch: B pressed, the hand at the well, held %.1f s" % max(held_s, EJECT_WAIT_S), flush=True)
        hold(spot, 1.0, 0.0, max(held_s, EJECT_WAIT_S))
        for n in range(1, SEAT_STEPS + 1):     # pull down, out of the well
            hold(moved(spot, UP_ROW, -pull / 100.0 * UNITS_PER_M * n / SEAT_STEPS), 1.0, 0.0, STEP_S)
        print(time.strftime("%H:%M:%S"), "catch: pulled down %.1f cm, held %.1f s" % (pull, max(held_s, EJECT_WAIT_S)), flush=True)
        hold(moved(spot, UP_ROW, -pull / 100.0 * UNITS_PER_M), 1.0, 0.0, max(held_s, EJECT_WAIT_S))
        hold(moved(spot, UP_ROW, -LOW_OUT_U), 1.0, 0.0, EJECT_WAIT_S)   # out of the well's reach, so it may catch again
        for n in range(1, SEAT_STEPS + 1):     # back up and push it home
            hold(moved(spot, UP_ROW, -LOW_OUT_U + (LOW_OUT_U + SEAT_CM / 100.0 * UNITS_PER_M) * n / SEAT_STEPS), 1.0, 1.0, STEP_S)
        print(time.strftime("%H:%M:%S"), "catch: back up and pushed %.1f cm past the well" % SEAT_CM, flush=True)
        hold(moved(spot, UP_ROW, SEAT_CM / 100.0 * UNITS_PER_M), 1.0, 0.0, LET_GO_S)
    elif what in ("rack", "seat"):
        rack = what == "rack"
        cm = float(nums[0]) if nums else (RACK_CM if rack else SEAT_CM)
        axis, sign, steps = (BACK_ROW, 1.0, RACK_STEPS) if rack else (UP_ROW, 1.0, SEAT_STEPS)   # back along the barrel / up the handle
        hold(spot, 1.0, 1.0, CLOSE_S)         # left trigger: close
        for n in range(1, steps + 1):
            hold(moved(spot, axis, sign * cm / 100.0 * UNITS_PER_M * n / steps), 1.0, 1.0, STEP_S)
        if held_s > 0:
            print(time.strftime("%H:%M:%S"), what, "held at the full %.1f cm for %.1f s" % (cm, held_s), flush=True)
            hold(moved(spot, axis, sign * cm / 100.0 * UNITS_PER_M), 1.0, 1.0, held_s)
        hold(moved(spot, axis, sign * cm / 100.0 * UNITS_PER_M), 1.0, 0.0, LET_GO_S)   # let go of the trigger
    hold(AWAY, 0.0, 0.0, AWAY_S)              # let go, the hand away
    print(time.strftime("%H:%M:%S"), what, "done", flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
