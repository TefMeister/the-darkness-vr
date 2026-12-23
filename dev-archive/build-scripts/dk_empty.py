"""dk_empty.py -- shoot the gun in the right hand empty and write down what its rounds do (DRK-027, port b094, 2026-12-23).

    python dk_empty.py <what> [<what> ...]     what = g<N> give.item N and take it, gg<N> give it TWICE (a long gun then has
                                               one spare magazine), w<N> holster.want N   (dk_two_all.py's words)

The game must be in a level on the pretend headset with VR Bench on and the robot's hands NOT running (both would speak
for the controllers). Per gun: the trigger is pulled in short bursts until the count stops falling, then two seconds of
looking, then B once and two seconds more. Every change of the gun's own line in holster.inv is printed with its time.

What is expected since b094:
  a gun our hand reload covers (1911, .50, SO2): stops at 1 round held back, reload.empty 1, the trigger dead until a magazine
  every other gun: goes to 0 (reload.not_ours counts one), then the game's own reload fills it while it has a spare
"""
import os, re, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_moves_all as A
import dk_shoot as S
import dk_two_all as T

BURST_S = 0.35            # the trigger held
GAP_S = 0.15              # and let go
STILL_BURSTS = 6          # this many bursts with no change: nothing more comes out
MAX_BURSTS = 90
LOOK_S = 2.5
B_HOLD_S = 0.25
AIM = (0.0, 5.0)          # straight ahead, a little up


def held_line():
    """the held item in inventory 0: (number, uid, rounds, size, spare)"""
    m = re.search(r"\*#(\d+) uid (-?\d+)[^\[]*\[(-?\d+)/(-?\d+) \+(-?\d+)/", T.get("holster.inv"))
    return tuple(int(v) for v in m.groups()) if m else None


class Watch:
    def __init__(self):
        self.t0, self.last = time.time(), None

    def look(self, why=""):
        now = held_line()
        if now != self.last:
            say = "nothing held" if now is None else "#%d uid %d  %d of %d, spare %d" % now
            print("    %5.1f s  %s  (empty %s, not_ours %s)%s" % (time.time() - self.t0, say, T.get("reload.empty"), T.get("reload.not_ours"), why), flush=True)
            self.last = now
        return now


def pull(on, b=None):
    y = S.HEAD_Y_M - S.DOWN[0]
    pr = S.I.pose_from_ypr((S.HAND_SIDE_M, y, -S.HAND_AHEAD_M), -AIM[0], AIM[1])
    pl = S.I.pose_from_ypr((-S.HAND_SIDE_M, y, -S.HAND_AHEAD_M), 0.0, 0.0)
    inp = S.I.Input().mode(poses="set", buttons="set")
    inp.hand(S.S.HAND_RIGHT, grip=pr, aim=pr, trigger=1.0 if on else 0.0, b=b)
    inp.hand(S.S.HAND_LEFT, grip=pl, aim=pl, trigger=0.0)
    S.I.write(inp)


def one(what):
    pull(False)
    if what.startswith("gg"):
        T.bring(what[1:])
        T.bring(what[1:])
        what = what[1:]
    else:
        T.bring(what)
    want = A.IS_TABLE.get(int(what[1:])) if what[0] == "g" else None
    if want is not None and not A.take_right_one(want):
        print("=== %s: did not come into the hand" % what)
        return
    print("=== %s: %s" % (what, T.get("gunmodel.gun_text").split(":")[0].strip('"')), flush=True)
    w = Watch()
    w.look("  before")
    still = 0
    for _ in range(MAX_BURSTS):
        was = w.last
        pull(True)
        time.sleep(BURST_S)
        pull(False)
        time.sleep(GAP_S)
        now = w.look()
        still = still + 1 if now == was else 0
        if still >= STILL_BURSTS:
            break
    end = time.time() + LOOK_S
    while time.time() < end:
        w.look("  after the last shot")
    print("    reload.text %s" % T.get("reload.text"))
    pull(False, b=True)
    time.sleep(B_HOLD_S)
    pull(False)
    end = time.time() + LOOK_S
    while time.time() < end:
        w.look("  after B")
    print("    gun now: %s; reload.text %s" % (T.get("gunmodel.gun_text").split(":")[0].strip('"'), T.get("reload.text")), flush=True)


def main(argv):
    if not argv:
        sys.exit(__doc__)
    try:
        for what in argv:
            one(what)
    finally:
        S.I.write(S.I.Input().mode(poses="pass", buttons="pass"))


if __name__ == "__main__":
    main(sys.argv[1:])
