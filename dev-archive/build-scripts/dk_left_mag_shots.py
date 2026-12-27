"""dk_left_mag_shots.py -- one picture per gun of the magazine in the left hand (DRK-069, port b109, 2026-12-27).

    python dk_left_mag_shots.py <picture prefix> g3 g2 g4 g15      g<N> = give.item N (dk_reload_all.py's words)

The game must be in a level on the pretend headset with VR Bench on. Per gun: it is given and taken, gets a reserve, the
left grip at the left hip takes a magazine, the hand is brought in front of the face and the game's window is saved as
<prefix>-<word>.png. Prints the readouts beside each picture. The picture prefix is a path outside every repo.
"""
import os, sys, time

import dk_reload_all as R
import dk_try as TRY

FRONT = (-0.10, -0.22, 0.42)      # where the hand is shown: right, up, forward from the head, metres
SETTLE_S = 1.2                    # the hand and the picture come to rest
HOLD_S = float(os.environ.get("DK_HOLD_S", "0"))   # the hand stays shown this long (for a picture taken by the simulator itself)
SHOW = (R.H.HEAD[0] + FRONT[0], R.H.HEAD[1] + FRONT[1], R.H.HEAD[2] - FRONT[2])


def one(prefix, what):
    R.frame(R.AWAY)
    R.T.bring(what)
    row = R.ROW.get(int(what[1:]))
    if row is not None:
        R.A.take_right_one(row)
    time.sleep(SETTLE_S)
    if R.n("reload.kind") == 2:
        R.T.bridge("set", "reload.set_mags", str(R.SPARE_MAGS))
    else:
        R.T.bridge("set", "give.select", "0")
        R.T.bridge("set", "give.item", what[1:])
        time.sleep(2.0)
        if row is not None:
            R.A.take_right_one(row)
    time.sleep(SETTLE_S)
    got = R.from_hip()
    R.glide(R.HIP, SHOW, 1.0)
    time.sleep(SETTLE_S)
    path = "%s-%s.png" % (prefix, what)
    TRY.take_shot(path)
    print("%s: %s | in the hand %s, gunmodel.left %d, draws %d, moved %s %s %s | %s" % (
        what, R.T.get("gunmodel.gun_text").split(":")[0].strip('"'), got, R.n("gunmodel.left"), R.n("gunmodel.left_draws"),
        R.T.get("gunmodel.left_off_x"), R.T.get("gunmodel.left_off_y"), R.T.get("gunmodel.left_off_z"), path), flush=True)
    if HOLD_S > 0:
        print("SHOWING %s for %d s" % (what, HOLD_S), flush=True)
    time.sleep(HOLD_S)
    R.glide(SHOW, R.HIP, 1.0)
    R.frame(R.HIP)                # let go: the magazine is dropped
    time.sleep(SETTLE_S)


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    try:
        for w in sys.argv[2:]:
            one(sys.argv[1], w)
    finally:
        R.I.write(R.I.Input().mode(poses="pass", buttons="pass"))    # the controllers are freed
