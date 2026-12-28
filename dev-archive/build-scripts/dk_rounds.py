"""dk_rounds.py -- one picture per gun of the loose rounds in the left hand (DRK-069, port b140, 2026-12-28).

    python dk_rounds.py <picture folder> g1 g8 [g16 g17]      g1 the combat shotgun, g8 the revolver; the WW1 rifle and the
                                                              Mauser only in an Otherworld level (OW1_Cannon)

A level on the pretend headset with VR Bench on; about 30 s a gun. Per gun: given with a spare, three shots fired, the left grip
at the left hip takes ammunition, the hand is held in front of the face and the headset's own picture is saved (outside every repo!), then
let go. PASS / FAIL: the rounds are drawn while they are held, as many as go in, and not after."""
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_reload_all as R  # noqa: E402
import vb_sim  # noqa: E402

FRONT = (-0.06, -0.16, 0.34)      # where the hand is shown: right, up, forward from the head, metres
SHOW = (R.H.HEAD[0] + FRONT[0], R.H.HEAD[1] + FRONT[1], R.H.HEAD[2] - FRONT[2])
SHOTS, SHOT_GAP_S = 3, 1.2
SETTLE_S = 1.2


def one(folder, what):
    R.frame(R.AWAY)
    R.T.bring(what)
    row = R.ROW[int(what[1:])]
    if not R.A.take_right_one(row):
        return R.T.check(False, "%s did not come into the hand" % what)
    time.sleep(SETTLE_S)
    if R.n("reload.kind") == 2:
        R.T.bridge("set", "reload.set_mags", str(R.SPARE_MAGS))
    else:
        R.T.bridge("set", "give.select", "0")
        R.T.bridge("set", "give.item", what[1:])
        time.sleep(2.0)
        R.A.take_right_one(row)
        time.sleep(SETTLE_S)
    for _ in range(SHOTS):
        R.one_shot()
        time.sleep(SHOT_GAP_S - R.WAIT_S)
    shown = "gunmodel.left_draws" if row == R.REVOLVER_ROW else "rounds.draws"
    got, d0 = R.from_hip(), R.n(shown)
    R.glide(R.HIP, SHOW, 1.0)
    time.sleep(SETTLE_S)
    os.makedirs(folder, exist_ok=True)
    path = os.path.join(folder, "rounds-%s.png" % what)
    vb_sim.screenshot(path, 2.0)
    d1 = R.n(shown)
    print("%s: %s | %s" % (what, R.T.get("gunmodel.gun_text").split(":")[0].strip('"'), R.T.get("rounds.text")), flush=True)
    R.T.check(got and d1 > d0, "drawn in the left hand: %s %d -> %d; %d rounds go in, %d drawn last, number %d, no room %d -> %s" % (
        shown, d0, d1, R.n("reload.goes_in"), R.n("rounds.n"), R.n("rounds.number"), R.n("rounds.no_block"), os.path.basename(path)))
    R.glide(SHOW, R.HIP, 1.0)
    R.frame(R.AWAY)
    time.sleep(SETTLE_S)
    d0 = R.n(shown)
    time.sleep(0.5)
    R.T.check(R.n(shown) == d0, "let go: nothing drawn any more")


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    try:
        for w in sys.argv[2:]:
            one(sys.argv[1], w)
    finally:
        R.I.write(R.I.Input().mode(poses="pass", buttons="pass"))
    print("FAILS %d" % R.T.g_fail)
