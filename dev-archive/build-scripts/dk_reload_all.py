"""dk_reload_all.py -- the hand reload of every gun, with the pretend hands (DRK-069, port b107, 2026-12-26).

    python dk_reload_all.py g3 g5 g2 g4 g1 g8 g15 g16 w1     g<N> = give.item N and take it, w<N> = holster.want N
                                                             (dk_two_all.py's words; no words = that list)

The game must be in a level on the pretend headset with VR Bench on and the robot's hands NOT running. Per gun:
  1  it is given, gets a reserve (two spare magazines written with reload.set_mags, or a second gun of its kind), and the
     hand reload covers it (reload.covered 1)
  2  shot dry: the last round is held back, the trigger dead (reload.empty 1)
  3  the left grip at the left hip: something in the left hand (reload.mag 1)
  4  a magazine gun: pushed home in its well; a rounds gun (shells, a clip): in on reaching its loading zone. The gun is
     full, the reserve went down
  5  a gun the hand can rack: a rack is due, the trigger still dead; racked at its handle / bolt / slide, or by a stroke of
     the pump: the trigger is free
  6  one shot: the count goes down by one
  7  a magazine gun only: B with rounds in it (the magazine falls), a fresh one from the hip pushed home: full again, no
     rack due
PASS / FAIL per line; the controllers are freed at the end. Shots are fired up into the air; no save is touched.
"""
import os, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_holster as H
import dk_moves_all as A
import dk_parts as P
import dk_two_all as T
import vb_input as I, vb_settings as S

DEFAULT = ["g3", "g5", "g2", "g4", "g1", "g8", "g15", "g16", "w1"]
ROW = dict(A.IS_TABLE)            # give number -> the gun's row in vr_gun_table.cpp
REVOLVER_GIVE, REVOLVER_ROW = 8, 3
MAUSER_GIVE, MAUSER_ROW = 17, 4
ROW.update({REVOLVER_GIVE: REVOLVER_ROW, MAUSER_GIVE: MAUSER_ROW})
TAP_S = 0.12                      # how long one trigger tap is held
SLIDE_TRAVEL = 1.6                # a slide's travel when the game does not say (hand units)
PUMP_ROW = 6                      # the combat shotgun: racked by its pump
SPARE_MAGS = 2
MAG_SEEN_S = 0.5                  # how long the left hand's magazine has to keep being drawn (b109)
BURST_S, GAP_S = 0.35, 0.15
MAX_BURSTS = 120
STEP_S = 0.08
STEPS = 8
LOW_U = 8.0                       # under the well, out of its reach, before coming up into it
APPROACH_U = 3.0                  # where the hand first meets the well: the magazine half way in
PUSH_U = 1.4                      # pushed up from there (the port seats at 1.0)
PUMP_PULL_U = 3.2                 # a full stroke of the pump (moves.pump_travel is 3.0)
WAIT_S = 0.7
UP_ROW, BACK_ROW = 2, 1


def frame(left_world, squeeze=0.0, ltrig=0.0, rtrig=0.0, b=None):
    pr = I.pose_from_ypr(P.RIGHT, 0.0, P.PITCH_DEG)
    pl = I.pose_from_ypr(left_world, 0.0, P.PITCH_DEG)
    inp = I.Input().mode(poses="set", buttons="set")
    inp.hand(S.HAND_RIGHT, grip=pr, aim=pr, trigger=rtrig, b=b)
    inp.hand(S.HAND_LEFT, grip=pl, aim=pl, squeeze=squeeze, trigger=ltrig)
    I.write(inp)


AWAY = P.left_at(P.AWAY)
HIP = tuple((H.HEAD[0] + H.SPOTS["lhip"][0], H.HEAD[1] + H.SPOTS["lhip"][1], H.HEAD[2] - H.SPOTS["lhip"][2]))


def glide(a, b, squeeze, ltrig=0.0):
    for n in range(1, STEPS + 1):
        t = n / STEPS
        frame(tuple(a[i] + (b[i] - a[i]) * t for i in range(3)), squeeze, ltrig)
        time.sleep(STEP_S)


def n(name):
    v = T.num(name)
    return -999 if v is None else int(v)


def spot(zone):
    return tuple(T.num("guns.%s_%s" % (zone, k)) or 0.0 for k in "xyz")


def shoot_dry():
    for _ in range(MAX_BURSTS):
        if n("reload.empty") == 1:
            return True
        frame(AWAY, rtrig=1.0)
        time.sleep(BURST_S)
        frame(AWAY)
        time.sleep(GAP_S)
    return n("reload.empty") == 1


def one_shot():
    before = n("reload.rounds")
    frame(AWAY, rtrig=1.0)
    time.sleep(TAP_S)
    frame(AWAY)
    time.sleep(WAIT_S)
    return before, n("reload.rounds")


def from_hip():
    frame(HIP)
    time.sleep(WAIT_S)
    frame(HIP, 1.0)
    time.sleep(WAIT_S)
    return n("reload.mag") == 1


def push_home():
    """a magazine in the left hand, at the hip: under the well, up into it, pushed"""
    well = spot("well")
    low = P.left_at(P.moved(well, UP_ROW, -LOW_U))
    entry = P.moved(well, UP_ROW, -APPROACH_U)
    glide(HIP, low, 1.0)
    glide(low, P.left_at(entry), 1.0)
    time.sleep(WAIT_S)
    for k in range(1, STEPS + 1):
        frame(P.left_at(P.moved(entry, UP_ROW, PUSH_U * k / STEPS)), 1.0)
        time.sleep(STEP_S)
    time.sleep(WAIT_S)
    frame(AWAY)
    time.sleep(WAIT_S)


def bring_in():
    """shells / a clip / rounds in the left hand, at the hip: to the loading zone"""
    well = P.left_at(spot("well"))
    glide(HIP, well, 1.0)
    time.sleep(WAIT_S)
    frame(AWAY)
    time.sleep(WAIT_S)


def rack(row):
    if row == PUMP_ROW:
        grip = spot("grip")
        frame(P.left_at(grip))
        time.sleep(WAIT_S)
        frame(P.left_at(grip), 1.0)
        time.sleep(WAIT_S)
        docked = n("dock.zone")
        frame(P.left_at(grip), 1.0, 1.0)
        time.sleep(WAIT_S)
        back = P.moved(grip, BACK_ROW, PUMP_PULL_U)
        glide(P.left_at(grip), P.left_at(back), 1.0, 1.0)
        time.sleep(WAIT_S)
        glide(P.left_at(back), P.left_at(grip), 1.0, 1.0)
        time.sleep(WAIT_S)
        frame(AWAY)
        time.sleep(WAIT_S)
        return "the pump (docked on zone %d)" % docked
    part = spot("part")
    travel = T.num("slide.travel") or SLIDE_TRAVEL
    frame(P.left_at(part))
    time.sleep(WAIT_S)
    frame(P.left_at(part), 1.0)
    time.sleep(WAIT_S)
    docked = n("dock.zone")
    frame(P.left_at(part), 1.0, 1.0)
    time.sleep(WAIT_S)
    back = P.moved(part, BACK_ROW, 1.5 * travel)
    glide(P.left_at(part), P.left_at(back), 1.0, 1.0)
    time.sleep(WAIT_S)
    frame(P.left_at(back), 1.0, 0.0)
    time.sleep(WAIT_S)
    frame(AWAY)
    time.sleep(WAIT_S)
    return "its handle / bolt / slide (docked on zone %d)" % docked


def one(what):
    frame(AWAY)
    T.bring(what)
    row = ROW.get(int(what[1:])) if what[0] == "g" else None
    if row is not None and not A.take_right_one(row):
        print("=== %s: did not come into the hand" % what, flush=True)
        T.check(False, "the gun in the right hand")
        return
    row = n("gunmodel.gun")
    print("=== %s: %s (table row %d)" % (what, T.get("gunmodel.gun_text").split(":")[0].strip('"'), row), flush=True)
    time.sleep(1.0)
    kind, load, size = n("reload.kind"), n("reload.load"), n("reload.size")
    if kind == 2:
        T.bridge("set", "reload.set_mags", str(SPARE_MAGS))
    elif what[0] == "g":
        T.bridge("set", "give.select", "0")
        T.bridge("set", "give.item", what[1:])
        time.sleep(2.0)
        if row is not None and row >= 0:      # the second one may have changed what is in the hand
            A.take_right_one(row)
            time.sleep(2.0)
    time.sleep(WAIT_S)
    if n("gunmodel.gun") != row or n("reload.covered") != 1:
        T.check(False, "1  the gun stayed in the right hand and is covered (now table row %d, covered %d): the level took it away?" % (n("gunmodel.gun"), n("reload.covered")))
        return
    kind, load, size = n("reload.kind"), n("reload.load"), n("reload.size")
    reserve = n("reload.game_mags") if kind == 2 else n("reload.spares")
    T.check(n("reload.covered") == 1 and load in (1, 2) and reserve > 0,
            "1  covered by the hand reload: reserve kind %d, loads the %s way, size %d, reserve %d" % (kind, {1: "magazine", 2: "loose ammunition"}.get(load, "?"), size, reserve))
    T.check(shoot_dry() and n("reload.rounds") == 1, "2  shot dry: the last round held back (count %d), reload.empty %d" % (n("reload.rounds"), n("reload.empty")))
    b0, b1 = one_shot()
    T.check(b0 == b1, "2  the trigger is dead while empty (count %d -> %d)" % (b0, b1))
    T.check(from_hip(), "3  the left grip at the left hip: in the left hand (%s)" % T.get("reload.text"))
    if load == 1:
        # 2026-12-27 (b109, DRK-069): the magazine is SEEN in the left hand on every magazine gun (the hand lent the gun's model)
        d0 = n("gunmodel.left_draws")
        time.sleep(MAG_SEEN_S)
        d1 = n("gunmodel.left_draws")
        T.check(n("gunmodel.left") == 1 and d1 > d0,
                "3  the magazine is drawn in the left hand (draws %d -> %d, lent %d, moved %s %s %s in the model; %s)"
                % (d0, d1, n("leftmag.lent"), T.get("gunmodel.left_off_x"), T.get("gunmodel.left_off_y"), T.get("gunmodel.left_off_z"), T.get("leftmag.text")))
        push_home()
        T.check(n("leftmag.lent") == 0, "4  pushed home: the left hand's record is given back (%s)" % T.get("leftmag.text"))
    else:
        # 2026-12-28 (b140, DRK-069): the loose rounds are SEEN too: the revolver's own (the lent model), the others' from the level's list
        shown = "gunmodel.left_draws" if row == REVOLVER_ROW else "rounds.draws"
        d0 = n(shown)
        time.sleep(MAG_SEEN_S)
        d1 = n(shown)
        T.check(d1 > d0, "3  the rounds are drawn in the left hand (%s %d -> %d, %d of them go in; %s)" % (shown, d0, d1, n("reload.goes_in"), T.get("rounds.text")))
        bring_in()
        d0 = n(shown)
        time.sleep(MAG_SEEN_S)
        T.check(n(shown) == d0, "4  and gone once they are in the gun")
    reserve2 = n("reload.game_mags") if kind == 2 else n("reload.spares")
    T.check(n("reload.rounds") == size and n("reload.mag") == 0 and n("reload.empty") == 0,
            "4  %s: the gun now %d of %d, reserve %d -> %d (%s)" % ("pushed home" if load == 1 else "brought to the loading zone", n("reload.rounds"), size, reserve, reserve2, T.get("reload.text")))
    due = n("reload.rack_due")
    if row == 3:
        T.check(due == 0, "5  the revolver owes no rack")
    else:
        b0, b1 = one_shot()
        T.check(due == 1 and b0 == b1, "5  a rack is due and the trigger still dead (rack_due %d, count %d -> %d)" % (due, b0, b1))
        how = rack(row)
        T.check(n("reload.rack_due") == 0, "5  racked at %s: the trigger is free (slide.racks %d, pump.racks %d)" % (how, n("slide.racks"), n("pump.racks")))
    b0, b1 = one_shot()
    T.check(0 <= b1 < b0, "6  it fires: the count %d -> %d" % (b0, b1))
    if load == 1:
        ej = n("reload.ejects")
        frame(AWAY, b=True)
        time.sleep(0.25)
        frame(AWAY)
        time.sleep(1.0)
        T.check(n("reload.ejects") == ej + 1, "7  B with rounds in it: the magazine is out (%s)" % T.get("reload.text"))
        ok = from_hip()
        push_home()
        T.check(ok and n("reload.rounds") == size and n("reload.rack_due") == 0,
                "7  a fresh one from the hip pushed home: %d of %d, no rack due, loose rounds %d (%s)" % (n("reload.rounds"), size, n("reload.bank"), T.get("reload.text")))
        b0, b1 = one_shot()
        T.check(0 <= b1 < b0, "7  and it fires: the count %d -> %d" % (b0, b1))


def main(argv):
    try:
        for what in (argv or DEFAULT):
            one(what)
    finally:
        I.write(I.Input().mode(poses="pass", buttons="pass"))
    print("FAILS %d" % T.g_fail)
    return 1 if T.g_fail else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
