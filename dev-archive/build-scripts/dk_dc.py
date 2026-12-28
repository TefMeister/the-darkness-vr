"""dk_dc.py -- the live check of the deep check's hand faults DC-001 to DC-004 (DRK-051..054, 2026-12-24 and -25).

    python dk_dc.py b            DC-001: 1911 in hand, journal open, B held shut it: no eject; the next B ejects
    python dk_dc.py two          DC-002: assault rifle in both hands with LG held, then put away: the two-hand aim lets go
    python dk_dc.py still        DC-003: a swinging right hand never teaches the gun its place; held still it does
    python dk_dc.py pistols      DC-004: the .50 and the SO2 beside the 1911: the wheel gives each, the hip the last one held
    python dk_dc.py              all four

The game must be in a level on the pretend headset (dk_place.py --keep). Under a minute each. PASS / FAIL per line, exit 0 =
all passed; the controllers are freed at the end. No shot is fired and no save touched. Port b095 fails the first three, b096
passes them; `pistols` needs a level whose files hold the .50 and the SO2 (NY3_Mansion) and fails on b098.
"""
import math, os, re, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.expanduser("~/github-backups/mcp-game-bridge-cubed/server"))
import dk_parts as P                       # also puts VR Bench's folder on the path
import dk_holster as H, dk_wheel as W
import vb_input as I, vb_settings as S
import bridge_client as B

SETTLE_S = 3.0            # a gun asked for: in the hand and its draw animation over
TAP_S = 0.15
JOURNAL_S = 2.0           # the journal's opening
B_HELD_S = 0.5            # B kept down past the menu's closing (the level is back 11 to 19 ms after the press)
AFTER_S = 1.5             # the eject's own time and the level's
ROUNDS = 3                # journal closed with B this many times
SWING_S = 6.0             # the hand kept on its circle
CIRCLE_M, CIRCLE_HZ = 0.20, 1.5   # 1.9 m a second: about 2 world units a reading, the limit is 0.5
WRITE_S = 0.006
POLL_S = 0.1              # between two looks at a value the game is asked to change
LEARN_S = 8.0             # held still: the pose must be back within this
RIFLE, RIFLE_NUMBER = 3, 13   # give.item's number for the assault rifle, and the weapon's own
PISTOL = 1                    # the item number every pistol has
FIFTY, SO2 = 15, 16           # give.item's numbers
NAMES = {7: "1911", 8: ".50", 12: "SO2", 6: "revolver"}   # by magazine size, as the port tells them apart
WHEEL_S = 1.0                 # the wheel held open, pointing at the slice
fails = 0


def check(ok, what):
    global fails
    print("  %s %s" % ("PASS" if ok else "FAIL", what), flush=True)
    fails += 0 if ok else 1


def frame(right=None, left=None, squeeze=0.0, yaw=0.0, **buttons):
    """the right hand in dk_parts' test hold (or at `right`), the left along the right controller's rows or resting"""
    pr = I.pose_from_ypr(right or P.RIGHT, yaw, P.PITCH_DEG)
    pl = I.pose_from_ypr(P.left_at(left or P.AWAY), 0.0, P.PITCH_DEG)
    menu = buttons.pop("menu", False)
    inp = I.Input().mode(poses="set", buttons="set")
    inp.hand(S.HAND_RIGHT, grip=pr, aim=pr, trigger=0.0, b=buttons.get("b", False), menu=menu)
    inp.hand(S.HAND_LEFT, grip=pl, aim=pl, squeeze=squeeze, trigger=0.0, menu=menu)
    I.write(inp)


def num(b, name):
    try:
        return float(b.get(name)[name].strip('"'))
    except (KeyError, ValueError, AttributeError):
        return None


def wait(b, name, want, secs):
    end = time.time() + secs
    while time.time() < end:
        if num(b, name) == want:
            return True
        time.sleep(POLL_S)
    return num(b, name) == want


def take(b, number):
    """asks only while it is not in the hand: asking for the weapon held puts it away (seen 2026-12-24)"""
    for _ in range(3):
        if num(b, "holster.held") == number and num(b, "gun.model_a"):
            return True
        b.set("holster.want", str(number))
        time.sleep(SETTLE_S)
    return num(b, "holster.held") == number and bool(num(b, "gun.model_a"))


def test_b(b):
    print("DC-001: the B that closes the journal", flush=True)
    frame()
    if not take(b, 1):
        return check(False, "NOT TESTED: the 1911 did not come into the hand")
    print("    gun: %s | reload.text %s" % (b.get("gunmodel.gun_text"), b.get("reload.text")), flush=True)
    before = num(b, "reload.ejects")
    for n in range(ROUNDS):
        frame(menu=True); time.sleep(TAP_S); frame(); time.sleep(JOURNAL_S)
        frame(b=True); time.sleep(B_HELD_S); frame(); time.sleep(AFTER_S)
        now = num(b, "reload.ejects")
        check(now == before, "journal closed with B, round %d: ejects %s -> %s" % (n + 1, before, now))
    before = num(b, "reload.ejects")
    frame(b=True); time.sleep(TAP_S); frame(); time.sleep(AFTER_S)
    now = num(b, "reload.ejects")
    check(before is not None and now == before + 1, "a B pressed in the level: ejects %s -> %s" % (before, now))


def rifle(b):
    b.set("give.select", "1")
    b.set("give.item", str(RIFLE))
    time.sleep(SETTLE_S)
    return num(b, "two.long") == 1 or (take(b, RIFLE_NUMBER) and num(b, "two.long") == 1)   # carried already: by its number


def grip_spot(b):
    return tuple(num(b, "guns.grip_" + k) or 0.0 for k in "xyz")


def test_two(b):
    print("DC-002: both hands on the rifle, then the rifle put away with LG held", flush=True)
    frame()
    if not rifle(b):
        return check(False, "NOT TESTED: the rifle did not come into the hand")
    held, spot = num(b, "holster.held"), grip_spot(b)
    print("    gun: %s | item #%s" % (b.get("gunmodel.gun_text"), held), flush=True)
    frame(left=spot); time.sleep(P.COME_IN_S)
    frame(left=spot, squeeze=1.0)
    check(wait(b, "two.active", 1, 2.0), "both hands on it: two.active %s" % num(b, "two.active"))
    b.set("holster.want", "0")
    gone = wait(b, "gun.model_a", 0, SETTLE_S)
    time.sleep(0.5)
    check(gone, "the rifle is put away (gun.model_a %s)" % num(b, "gun.model_a"))
    check(num(b, "two.active") == 0, "LG still held, no gun: two.active %s" % num(b, "two.active"))
    if held:                               # and it takes hold again afterwards
        frame()
        take(b, int(held))
        spot = grip_spot(b)
        frame(left=spot); time.sleep(P.COME_IN_S)
        frame(left=spot, squeeze=1.0)
        check(wait(b, "two.active", 1, 2.0), "taken again: both hands aim it, two.active %s" % num(b, "two.active"))
    frame()


def test_still(b):
    print("DC-003: a swinging hand does not teach the gun its place", flush=True)
    frame()
    if num(b, "two.long") != 1 and not rifle(b):
        return check(False, "NOT TESTED: the rifle did not come into the hand")
    time.sleep(1.0)
    n0 = num(b, "gunmodel.rel_n")
    t0 = time.time()
    n_start, asked = None, False
    while time.time() - t0 < SWING_S:
        a = 2 * math.pi * CIRCLE_HZ * (time.time() - t0)
        frame(right=(P.RIGHT[0] + CIRCLE_M * math.sin(a), P.RIGHT[1] + CIRCLE_M * (1 - math.cos(a)) * 0.5 + CIRCLE_M * 0.0, P.RIGHT[2] + CIRCLE_M * math.cos(a) - CIRCLE_M))
        if not asked and time.time() - t0 > 1.0:
            n_start = num(b, "gunmodel.rel_n")
            b.set("guns.lineup_redo", "1")
            asked = True
        time.sleep(WRITE_S)
    n_end, text = num(b, "gunmodel.rel_n"), str(b.get("guns.lineup_text"))
    print("    samples: still %s, swinging %s -> %s | %s" % (n0, n_start, n_end, text), flush=True)
    check(n_start is not None and n_end - n_start <= 15, "%.0f s of swinging gave %s samples" % (SWING_S - 1.0, (n_end or 0) - (n_start or 0)))
    check("lined up" not in text, "no new pose while it swung")
    frame()
    end, back = time.time() + LEARN_S, None
    while time.time() < end and back is None:
        if "lined up" in str(b.get("guns.lineup_text")):
            back = LEARN_S - (end - time.time())
        time.sleep(POLL_S)
    check(back is not None, "held still: the pose is back after %s s | %s" % ("%.1f" % back if back else "more than %.0f" % LEARN_S, b.get("guns.lineup_text")))


def bag(b):
    """inventory 0 from holster.inv, in its order: (number, uid, magazine size, in hand)"""
    text = str(b.get("holster.inv")["holster.inv"]).split("|")[0]
    return [(int(m[2]), int(m[3]), int(m[5]), bool(m[1])) for m in
            re.finditer(r"(\*?)#(\d+) uid (-?\d+) class \d+ f2 0x[0-9A-F]+ \[(-?\d+)/(-?\d+)", text)]


def in_hand(b):
    return next(((n, mag) for n, _, mag, held in bag(b) if held), None)


def slices(b):
    """the right wheel's slices as the port lays them: the kinds in carrying order, the empty hands last"""
    kinds = []
    for n, _, mag, _ in bag(b):
        if (n, mag) not in kinds:
            kinds.append((n, mag))
    return [k for k in kinds if k[0] != 0] + [k for k in kinds if k[0] == 0]


def pick(b, kind):
    s = slices(b)
    W.hold(W.BEFORE_S, s.index(kind), len(s))
    W.hold(WHEEL_S, s.index(kind), len(s), b=True)          # the stick click opens nothing since DRK-085
    W.hold(SETTLE_S, s.index(kind), len(s))


def hip():
    H.put(H.SPOTS["rhip"], 0.0, H.HOLD_BEFORE_S)
    H.put(H.SPOTS["rhip"], 1.0, 0.5)
    H.put(H.SPOTS["rhip"], 0.0, H.LET_GO_S)
    H.put(H.FRONT, 0.0, SETTLE_S)


def test_pistols(b):
    print("DC-004: every pistol carried can be taken out", flush=True)
    frame()
    b101 = b.request("get holster.place_ms").ok
    if b101:                          # the untouched hip, and a gun from the wheel that waits for no holster
        b.set("holster.reset", "1")
        b.set("holster.place_ms", "0")
    for g in (FIFTY, SO2):
        have = {mag for n, _, mag, _ in bag(b) if n == PISTOL}
        if {FIFTY: 8, SO2: 12}[g] not in have:
            b.set("holster.want", "0") if in_hand(b) and in_hand(b)[0] else None   # empty hands: a second pistol met with one held is dual wield
            time.sleep(SETTLE_S)
            b.set("give.select", "0")
            b.set("give.item", str(g))
            time.sleep(SETTLE_S)
    print("    carried: %s" % bag(b), flush=True)
    pistols = [k for k in slices(b) if k[0] == PISTOL]
    if len(pistols) < 2:
        return check(False, "NOT TESTED: only %d kind(s) of pistol carried" % len(pistols))
    for kind in pistols + pistols[:1]:
        name = NAMES.get(kind[1], "magazine %d" % kind[1])
        if kind not in slices(b):   # 2026-12-26: the game took it as the hidden left partner (inventory 2)
            check(False, "the wheel's %s: it left the carried list | %s" % (name, b.get("holster.inv")))
            continue
        pick(b, kind)
        check(in_hand(b) == kind, "the wheel's %s: in hand %s | %s" % (name, in_hand(b), b.get("wheel.text")))
        spares = sum(1 for n, _, mag, held in bag(b) if (n, mag) == kind and not held)
        # 2026-12-26 (DRK-066, port b103): the hidden left gun (inventory 2, its number + 512) of the same kind counts too
        left = str(b.get("holster.inv")["holster.inv"]).split("|")[1:2]
        spares += sum(1 for m in re.finditer(r"#(\d+) uid -?\d+ class \d+ f2 0x[0-9A-F]+ \[-?\d+/(-?\d+)", left[0] if left else "")
                      if (int(m[1]) & ~512, int(m[2])) == kind)
        check((num(b, "reload.spares") or 0) <= spares, "its spares are its own kind only: %s (carried: %d)" % (num(b, "reload.spares"), spares))
    last = pistols[-1]
    pick(b, last)
    hip()
    check(in_hand(b) is None or in_hand(b)[0] == 0, "the hip puts it away: in hand %s" % (in_hand(b),))
    hip()
    check(in_hand(b) == last, "the hip gives the one last in hand (%s): in hand %s" % (NAMES.get(last[1]), in_hand(b)))
    if b101:
        b.set("holster.place_ms", "10000")
    frame()


def main(argv):
    todo = argv or ["b", "two", "still", "pistols"]
    with B.Bridge(B.resolve("darknessrecomp.exe")) as b:
        try:
            for what in todo:
                {"b": test_b, "two": test_two, "still": test_still, "pistols": test_pistols}[what](b)
        finally:
            if b.request("get holster.place_ms").ok:   # 2026-12-26: never leave the pistols part's 0 behind
                b.set("holster.place_ms", "10000")
            I.write(I.Input().mode(poses="pass", buttons="pass"))
    print("%d failed" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
