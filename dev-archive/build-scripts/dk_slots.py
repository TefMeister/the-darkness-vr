"""dk_slots.py -- the live check of the ten holster slots and the wheel on B (DRK-063, DRK-064, DRK-046; port b101, 2026-12-25).

    python dk_slots.py            all of it, about two minutes; ends with the slots as at the first start
    python dk_slots.py leave      the same, but leaves two guns at the right back (then restart the game) ...
    python dk_slots.py kept       ... and this says whether the slots are still there after the restart

The game must be in a level on the pretend headset (dk_place.py --keep) that carries the 1911, the Darkness Guns and takes
the .50 and the assault rifle (NY3_Mansion). One shot is fired at the end; no save is touched. PASS / FAIL per line, exit
0 = all passed; the controllers are freed at the end. b099 must FAIL it (B opens no wheel there), or it proves nothing.
"""
import sys, time

import dk_dc as D
import dk_holster as H, dk_wheel as W
import vb_input as I
import bridge_client as B

B_OPEN_S = 0.6            # B held: past the 0.25 s, with the pointer on its slice
QUICK_S, LONG_S = 0.15, 0.7   # the right grip: under / over the 0.4 s
FIRE_S = 0.15
WAIT_OUT_MS = 500         # a short holster.place_ms, to see a gun stop waiting
DARKNESS_GUNS, SMALL = 7, (D.PISTOL, 7)
FIRST = "rhip.short = 1 any"


def text(b, name):
    return str(b.get(name)[name]).strip('"')


def slot(b, name):
    """what holster.slots says of one slot: (number, magazine size), or None when it is empty"""
    for part in text(b, "holster.slots").split("|"):
        key, _, gun = part.partition("=")
        if key.strip() == name:
            w = gun.split()
            return (int(w[0]), w[1]) if w and w[0] != "0" else None
    return None


def pick(b, kind):
    """the gun wheel with B: held, aimed at the slice, let go"""
    s = D.slices(b)
    W.hold(W.BEFORE_S, s.index(kind), len(s))
    W.hold(B_OPEN_S, s.index(kind), len(s), b=True)
    W.hold(D.SETTLE_S, s.index(kind), len(s))


def grip(spot, secs):
    H.put(H.SPOTS[spot], 0.0, H.HOLD_BEFORE_S)
    H.put(H.SPOTS[spot], 1.0, secs)
    H.put(H.SPOTS[spot], 0.0, H.LET_GO_S)
    H.put(H.FRONT, 0.0, D.SETTLE_S)


def empty(b):
    held = D.in_hand(b)
    return held is None or held[0] == 0


def put_in(b, kind, spot, secs, name):
    pick(b, kind)
    D.check(D.in_hand(b) == kind, "B held, aimed, let go: %s in hand %s" % (kind, D.in_hand(b)))
    D.check(D.num(b, "holster.waiting") == 1, "it waits for a holster")
    grip(spot, secs)
    got = slot(b, name)
    D.check(got is not None and got[0] == kind[0], "put in %s: %s" % (name, text(b, "holster.slots")))
    D.check(empty(b), "and it left the hand: %s" % (D.in_hand(b),))


def out_and_back(b, kind, spot, secs):
    grip(spot, secs)
    D.check(D.in_hand(b) == kind, "%s, %.2f s: %s comes out: %s" % (spot, secs, kind, D.in_hand(b)))
    grip(spot, QUICK_S)
    D.check(empty(b), "the grip there again puts it away: %s" % (D.in_hand(b),))


def test_b_button(b):
    print("DRK-046: a quick B ejects, a held B opens the wheel", flush=True)
    if not D.take(b, D.PISTOL):
        return D.check(False, "NOT TESTED: no pistol came into the hand")
    opens, ejects = D.num(b, "wheel.opens"), D.num(b, "reload.ejects")
    W.hold(B_OPEN_S, -1, 1, b=True)
    W.hold(D.AFTER_S, -1, 1)
    D.check(D.num(b, "wheel.opens") == opens + 1 and D.num(b, "reload.ejects") == ejects, "held: the wheel opened, no magazine out")
    W.hold(D.TAP_S, -1, 1, b=True)
    W.hold(D.AFTER_S, -1, 1)
    D.check(D.num(b, "wheel.opens") == opens + 1 and D.num(b, "reload.ejects") == ejects + 1, "quick: the magazine out, no wheel")


def test_slots(b, leave):
    print("DRK-063 / DRK-064: any gun in any slot, short and long", flush=True)
    D.frame()
    b.set("holster.reset", "1")
    b.set("holster.place_ms", "10000")   # 2026-12-26: a dk_dc.py that stopped half way left 0 here: 17 lines failed for nothing
    time.sleep(D.SETTLE_S)
    D.check(FIRST in text(b, "holster.slots"), "the first start: %s" % text(b, "holster.slots"))
    b.set("holster.want", "0")
    time.sleep(D.SETTLE_S)
    for item in (D.FIFTY, D.RIFLE):
        b.set("give.select", "0")
        b.set("give.item", str(item))
        time.sleep(D.SETTLE_S)
    kinds = D.slices(b)
    print("    carried: %s" % kinds, flush=True)
    rifle = next((k for k in kinds if k[0] == D.RIFLE_NUMBER), None)
    dark = next((k for k in kinds if k[0] == DARKNESS_GUNS), None)
    fifty = (D.PISTOL, 8)
    if None in (rifle, dark) or fifty not in kinds or SMALL not in kinds:
        return D.check(False, "NOT TESTED: this level lacks one of the 1911, .50, rifle, Darkness Guns")
    put_in(b, rifle, "rback", QUICK_S, "rback.short")
    put_in(b, dark, "rback", LONG_S, "rback.long")
    out_and_back(b, rifle, "rback", QUICK_S)
    out_and_back(b, dark, "rback", LONG_S)
    if leave:
        return print("    left as it is: %s" % text(b, "holster.slots"), flush=True)
    put_in(b, fifty, "rhip", LONG_S, "rhip.long")
    out_and_back(b, SMALL, "rhip", QUICK_S)
    out_and_back(b, fifty, "rhip", LONG_S)
    put_in(b, rifle, "lshoulder", QUICK_S, "lshoulder.short")
    D.check(slot(b, "rback.short") is None, "moved to the left shoulder: its old slot is empty")
    out_and_back(b, dark, "rback", QUICK_S)   # the only gun left there: a short press gives it too
    b.set("holster.place_ms", str(WAIT_OUT_MS))
    pick(b, SMALL)
    was = text(b, "holster.slots")
    grip("rshoulder", QUICK_S)
    D.check(text(b, "holster.slots") == was, "waited too long: the shoulder stays empty")
    b.set("holster.place_ms", "10000")
    pick(b, rifle)
    waited = D.num(b, "holster.waiting")
    s = D.slices(b)
    W.hold(FIRE_S, -1, len(s), trigger=1.0)
    W.hold(D.AFTER_S, -1, len(s))
    D.check(waited == 1 and D.num(b, "holster.waiting") == 0, "a shot: the rifle is in use, it no longer waits")
    b.set("holster.want", "0")
    b.set("holster.reset", "1")
    time.sleep(D.SETTLE_S)
    D.check(FIRST in text(b, "holster.slots") and slot(b, "rback.long") is None, "back to the first start")


def main(argv):
    what = argv[0] if argv else "all"
    with B.Bridge(B.resolve("darknessrecomp.exe")) as b:
        try:
            if what == "kept":
                D.check(slot(b, "rback.short") is not None and slot(b, "rback.long") is not None,
                        "after the restart: %s" % text(b, "holster.slots"))
                b.set("holster.reset", "1")
                time.sleep(D.SETTLE_S)
            else:
                test_slots(b, what == "leave")
                test_b_button(b)
        finally:
            I.write(I.Input().mode(poses="pass", buttons="pass"))
    print("%d failed" % D.fails)
    return 1 if D.fails else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
