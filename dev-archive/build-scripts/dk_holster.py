"""dk_holster.py -- put the pretend right hand at a body spot and squeeze its grip (DRK-015 holsters, 2026-11-30).

    python dk_holster.py <spot> [squeeze seconds] [--front]
    python dk_holster.py pass

<spot>: rhip, rshoulder, lshoulder, lhip, rback (the port's built-in places, vr_holster_logic.h, from a head at the simulator's
standing height looking straight ahead along -Z). The hand is held there HOLD_BEFORE_S with the grip open (so the port
sees it come in), squeezed for [squeeze seconds] (default 1), then opened, then moved back in front of the body
(--front only moves it in front, no spot). The controllers STAY where they were put when the script ends
(`dk_holster.py pass` frees them: do it before closing the game). Read holster.* through the bridge and the [HOLSTER]
lines in the game's log.
"""
import os, sys, time

VB = os.path.expanduser("~/github-backups/_lanes-next-wt/plugins/lanes/tools/vrbench")
sys.path.insert(0, VB)
import vb_input as I, vb_settings as S

HEAD = (0.0, 1.7, 0.0)        # the simulator's standing head (KNOWN.md)
SPOTS = {                     # right, up, forward from the head, metres (vr_holster_logic.h)
    "rhip": (0.20, -0.35, 0.10), "rshoulder": (0.15, -0.10, -0.10),
    "lshoulder": (-0.15, -0.10, -0.10), "lhip": (-0.20, -0.35, 0.10),
    "rback": (0.22, -0.35, -0.30),   # 2026-12-25, port b101
}
FRONT = (0.15, -0.12, 0.38)   # the hand in view (dk_dock.py's place)
PITCH_DEG = 60.0
REWRITE_S = 0.1
HOLD_BEFORE_S = 0.8
LEFT_REST = (-0.15, -0.12, 0.38)   # the left hand meanwhile: in front, left (right, up, forward from the head)
LET_GO_S, FRONT_S = 0.3, 0.5


def put(place, squeeze, secs):
    p = (HEAD[0] + place[0], HEAD[1] + place[1], HEAD[2] - place[2])
    pose = I.pose_from_ypr(p, 0.0, PITCH_DEG)
    left = I.pose_from_ypr((HEAD[0] + LEFT_REST[0], HEAD[1] + LEFT_REST[1], HEAD[2] - LEFT_REST[2]), 0.0, PITCH_DEG)
    end = time.time() + secs
    while time.time() < end:
        inp = I.Input().mode(poses="set", buttons="set")
        inp.hand(S.HAND_RIGHT, grip=pose, aim=pose, squeeze=squeeze)
        inp.hand(S.HAND_LEFT, grip=left, aim=left)
        I.write(inp)
        time.sleep(REWRITE_S)


def main(argv):
    if not argv:
        sys.exit(__doc__)
    if argv[0] == "pass":
        I.write(I.Input().mode(poses="pass", buttons="pass"))
        print("controllers free")
        return
    if argv[0] == "--front":
        put(FRONT, 0.0, FRONT_S)
        print(time.strftime("%H:%M:%S"), "right hand in front", flush=True)
        return
    spot = SPOTS[argv[0]]
    secs = float(argv[1]) if len(argv) > 1 else 1.0
    put(spot, 0.0, HOLD_BEFORE_S)
    put(spot, 1.0, secs)
    put(spot, 0.0, LET_GO_S)
    put(FRONT, 0.0, FRONT_S)
    print(time.strftime("%H:%M:%S"), "squeezed at", argv[0], flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
