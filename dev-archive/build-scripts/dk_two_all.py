"""dk_two_all.py -- every gun into the right hand in turn: is it known, placed and lined up, and does a long gun take
the left hand on its front grip and aim from both hands (DRK-027 / DRK-024, 2026-12-22).

    python dk_two_all.py                 the default list (the six guns reached on 2026-12-07, then the give table's others)
    python dk_two_all.py w13 w4 g8 ...   w<N> = holster.want N (a weapon number already carried), g<N> = give.item N
                                         (vr_give_logic.cpp's table, 1-based; with give.select 1 the game also selects it;
                                         a given gun that does not come into the hand by itself is then taken by the
                                         uid it got: holster.want_uid, port b089), u<N> = holster.want_uid N
    --no-giveall                         do not give the whole table first (then each g<N> is a fresh pickup and comes
                                         into the hand by itself; a gun already carried does not)

The game must be in a level on the pretend headset (VR Bench on); `give.set 2` is sent first. Per gun, one block:
  what it is      gun.model_a, the table's gun (gunmodel.gun), guns.placed, two.long, the learned barrel line
  for a long gun  A  the left hand at the gun's own front grip, grip squeezed: docked on the grip and aimed by both hands
                  B  the left hand moved OFF_U to the side, still squeezed: still both hands (the aim follows the hand)
                  C  the grip let go: the gun back in the right hand alone
  for a gun placed on its model (port b089: its other zones take the hand too)
                  D  the left hand at its handle / bolt, squeezed: docked on it; the trigger closed and the hand pulled
                     back the slide's travel, then opened: one rack counted
                  E  the left hand at its magazine / drum / loading port, squeezed: docked on it
PASS / FAIL per line; the controllers are freed at the end. Nothing here fires a shot or touches a save.
"""
import os, re, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_parts as P  # noqa: E402  (also puts VR Bench's folder on the path)
import vb_input as I, vb_settings as S  # noqa: E402

BRIDGE = os.path.join(os.path.expanduser("~"), "github-backups", "mcp-game-bridge-cubed", "tools", "bridge_cli.py")
DEFAULT = ["w1", "w13", "w4", "w14", "w21", "w20", "g6", "g7", "g8", "g9", "g10", "g11", "g12", "g13", "g14"]
GIVE_ALL = "2"                # give.set: the whole item table
GIVE_WAIT_S = 6.0
SETTLE_SAMPLES = 60           # gunmodel.rel_n past this: the drawn gun's place is learned
SAME_GUN_STEP = 400           # the sample count grew by less than this between two looks: still the same gun
SETTLE_TRIES = 30
SETTLE_STEP_S = 0.5
AFTER_SETTLE_S = 3.0          # the gun's own hand pose is taken after about 2 s held
COME_IN_S = 0.6               # the left hand at the spot, grip open, before the squeeze
HOLD_S = 1.5                  # each of A, B, C held this long before its readout
OFF_U = 3.0                   # B: the left hand this far to the gun's right of the grip spot (world units, 7.6 cm)
SAME = 0.1
ZONE_GRIP, ZONE_PART, ZONE_WELL, ZONE_NONE = 0, 1, 2, -1
LIVE_PART, LIVE_WELL = 2, 4   # guns.live's bits
UID_WAIT_S = 2.0              # after a give: the readout (4 a second) has the new item
GIVE_TRIES = 4                # looks for the given item, UID_WAIT_S apart
RACK_MORE = 1.15              # D: the hand pulled this share of the slide's travel
REDO_WAIT_S = 6.0             # guns.lineup_redo: about 2 s to take the pose, then the place learned again
ALONG = 0.97                  # a lined-up gun's barrel is at least this much along the controller's line
SETTLED = 0.999               # below this the gun's own pose may not be taken yet: the line-up is asked for again (the SMG's zones moved mid-check once, b091)

g_fail = 0


def check(ok, what):
    global g_fail
    print("    %s %s" % ("PASS" if ok else "FAIL", what), flush=True)
    if not ok:
        g_fail += 1


def bridge(*words):
    r = subprocess.run([sys.executable, BRIDGE, "darknessrecomp.exe", *words], capture_output=True, text=True)
    return r.stdout.strip()


def get(name):
    out = bridge("get", name)
    return out.split("=", 1)[1] if out.startswith(name + "=") else ""


def num(name):
    try:
        return float(get(name))
    except ValueError:
        return None


def near(a, b):
    return a is not None and abs(a - b) <= SAME


def hands(left_rows, squeeze, trigger=0.0):
    """the right hand in dk_parts' test hold; the left at a spot along the right controller's rows, or resting"""
    pr = I.pose_from_ypr(P.RIGHT, 0.0, P.PITCH_DEG)
    pl = I.pose_from_ypr(P.left_at(left_rows if left_rows else P.AWAY), 0.0, P.PITCH_DEG)
    inp = I.Input().mode(poses="set", buttons="set")
    inp.hand(S.HAND_RIGHT, grip=pr, aim=pr, trigger=0.0)
    inp.hand(S.HAND_LEFT, grip=pl, aim=pl, squeeze=squeeze, trigger=trigger)
    I.write(inp)


def carried():
    """inventory 0 out of holster.inv: [(number, uid, in hand)]"""
    text = get("holster.inv")
    k = text.find("inv0(")
    if k < 0:
        return []
    part = text[k:].split("|")[0]
    return [(int(n), int(u), star == "*") for star, n, u in re.findall(r"(\*?)#(\d+) uid (-?\d+)", part)]


def bring(what):
    before = get("gun.model_a")
    if what[0] == "w":
        bridge("set", "holster.want", what[1:])
    elif what[0] == "u":
        bridge("set", "holster.want_uid", what[1:])
    else:
        had = set(u for _, u, _ in carried())
        bridge("set", "give.select", "1")
        bridge("set", "give.item", what[1:])
        new = []
        for _ in range(GIVE_TRIES):   # the give waits its turn (one name every 250 ms, on Jackie's own tick)
            time.sleep(UID_WAIT_S)
            new = [(n, u, star) for n, u, star in carried() if u not in had]
            if new:
                break
        print("    give %s: %s; new in inventory 0: %s" % (what[1:], get("give.text"), new or "nothing"), flush=True)
        if new and not any(star for _, _, star in new):   # carried, but none of the new ones is in the hand: the game picked another of its number
            bridge("set", "holster.want_uid", str(new[-1][1]))
            time.sleep(UID_WAIT_S)
            print("    taken by its uid %d: %s (answer %s)" % (new[-1][1], get("holster.text"), get("holster.uid_answer")), flush=True)
    last = -1.0
    for _ in range(SETTLE_TRIES):
        time.sleep(SETTLE_STEP_S)
        n = num("gunmodel.rel_n")
        if n is not None and n > SETTLE_SAMPLES and n < last + SAME_GUN_STEP and get("gun.model_a") not in ("", "0"):
            if last >= 0:
                break
        last = n if n is not None else last
    time.sleep(AFTER_SETTLE_S)
    return before


def barrel(text):
    """the learned barrel line 'barrel x -> a b c' out of gunmodel.gun_text: (right, back, up), or None"""
    k = text.find("barrel x -> ")
    if k < 0:
        return None
    try:
        return tuple(float(v.strip(",")) for v in text[k + len("barrel x -> "):].split()[:3])
    except ValueError:
        return None


def one(what, seen):
    hands(None, 0.0)
    bring(what)
    model, gun, placed, is_long = get("gun.model_a"), get("gunmodel.gun"), get("guns.placed"), get("two.long")
    text = get("gunmodel.gun_text").strip('"')
    name = text.split(":")[0] if text else "?"
    held = get("holster.held")
    print("%s  model %s, item #%s: %s  (table gun %s, placed %s, long %s)" % (what, model, held, name, gun, placed, is_long), flush=True)
    if model in ("", "0"):
        check(False, "nothing came into the right hand")
        return
    if model in seen:
        print("    (the same model as %s: not a new gun)" % seen[model], flush=True)
        return
    seen[model] = what
    check(gun not in ("", "-1"), "the gun is in the port's table (its own zones)")
    b = barrel(text)
    if b is not None and -b[1] < SETTLED:   # taken in the give's own hold, or not taken yet: ask the port to take its pose again
        print("    (barrel %.2f %.2f %.2f: asking for the line-up again)" % b, flush=True)
        bridge("set", "guns.lineup_redo", "1")
        time.sleep(REDO_WAIT_S)
        text = get("gunmodel.gun_text").strip('"')
        b = barrel(text)
        print("    line-up: %s" % get("guns.lineup_text"), flush=True)
    check(b is not None and -b[1] >= ALONG, "its barrel lies along the controller's line (%s)" % (("%.2f %.2f %.2f" % b) if b else "no place learned: " + text[-60:]))
    grip = tuple(num("guns.grip_" + k) for k in "xyz")
    try:
        other_zones(placed)
    finally:
        hands(None, 0.0)
        time.sleep(COME_IN_S)
    if is_long != "1":
        if placed == "1" and all(v is not None for v in grip):   # a short gun placed on its model (the SMG): its front grip only docks
            hands(grip, 0.0)
            time.sleep(COME_IN_S)
            hands(grip, 1.0)
            time.sleep(HOLD_S)
            check(near(num("dock.zone"), ZONE_GRIP) and near(num("two.active"), 0), "left hand at its front grip (%.1f %.1f %.1f), squeezed: docked there, no two-hand aim (a short gun)" % grip)
            hands(None, 0.0)
        return
    if any(v is None for v in grip):
        check(False, "no front grip readout")
        return
    hands(grip, 0.0)
    time.sleep(COME_IN_S)
    frames0 = num("two.frames")
    hands(grip, 1.0)
    time.sleep(HOLD_S)
    check(near(num("dock.zone"), ZONE_GRIP) and near(num("two.active"), 1), "A  left hand at its front grip (%.1f %.1f %.1f), squeezed: docked there, aimed by both hands" % grip)
    hands((grip[0] + OFF_U, grip[1], grip[2]), 1.0)
    time.sleep(HOLD_S)
    frames1 = num("two.frames")
    check(near(num("two.active"), 1) and frames1 is not None and frames0 is not None and frames1 > frames0, "B  the left hand %.0f units to the side: still both hands, the aim running (%s solves)" % (OFF_U, (frames1 or 0) - (frames0 or 0)))
    hands((grip[0] + OFF_U, grip[1], grip[2]), 0.0)
    time.sleep(HOLD_S)
    check(near(num("two.active"), 0) and near(num("dock.zone"), ZONE_NONE), "C  the grip let go: the gun in the right hand alone")


def other_zones(placed):
    """D and E: the gun's handle / bolt and its magazine / drum / port, when they take the hand (guns.live)"""
    live = num("guns.live")
    if placed != "1" or live is None:
        return
    live = int(live)
    if live & LIVE_PART:
        spot = tuple(num("guns.part_" + k) for k in "xyz")
        travel = num("slide.travel") or 0.0
        racks0 = num("slide.racks")
        hands(spot, 0.0)
        time.sleep(COME_IN_S)
        hands(spot, 1.0)
        time.sleep(HOLD_S)
        check(near(num("dock.zone"), ZONE_PART), "D  left hand at its handle / bolt (%.1f %.1f %.1f), squeezed: docked on it" % spot)
        hands(spot, 1.0, 1.0)
        time.sleep(COME_IN_S)
        back = (spot[0], spot[1] + RACK_MORE * travel, spot[2])
        hands(back, 1.0, 1.0)
        time.sleep(HOLD_S)
        pulled = num("slide.back")
        hands(back, 1.0, 0.0)
        time.sleep(HOLD_S)
        racks1 = num("slide.racks")
        check(pulled is not None and pulled > 0.5 * travel and racks1 is not None and racks0 is not None and racks1 == racks0 + 1,
              "D  closed and pulled back: the part came %.2f of %.2f units with the hand, opened: one rack (%s -> %s)" % (pulled or 0, travel, racks0, racks1))
        hands(None, 0.0)
        time.sleep(COME_IN_S)
    else:
        print("    (no live handle / bolt zone on this gun)", flush=True)
    if live & LIVE_WELL:
        spot = tuple(num("guns.well_" + k) for k in "xyz")
        hands(spot, 0.0)
        time.sleep(COME_IN_S)
        hands(spot, 1.0)
        time.sleep(HOLD_S)
        check(near(num("dock.zone"), ZONE_WELL), "E  left hand at its magazine / drum / port (%.1f %.1f %.1f), squeezed: docked on it" % spot)
        hands(None, 0.0)
        time.sleep(COME_IN_S)
    else:
        print("    (no live magazine zone on this gun)", flush=True)


def main(argv):
    todo = [a for a in argv if a[:1] in "wgu" and a[1:].isdigit()] or DEFAULT
    if "--no-giveall" not in argv:   # a gun not carried yet comes into the hand by itself when given (give.select 1)
        bridge("set", "give.set", GIVE_ALL)
        time.sleep(GIVE_WAIT_S)
    print("give: %s; carried: %s" % (get("give.text"), get("holster.inv")), flush=True)
    seen = {}
    try:
        for what in todo:
            one(what, seen)
    finally:
        I.write(I.Input().mode(poses="pass", buttons="pass"))
    print("guns seen: %d   FAILS=%d" % (len(seen), g_fail))
    return 1 if g_fail else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
