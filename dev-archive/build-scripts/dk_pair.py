"""dk_pair.py -- the live check of the hidden left partner (DRK-066; port b102, 2026-12-26).

    python dk_pair.py            about three minutes

The game must be in NY3_Mansion on the pretend headset (dk_place.py --keep). Gives the .50 and the SO2, then takes each
pistol from the wheel and reads the player's items: the gun the game keeps hidden in the left hand (inventory 2) must be
of the right gun's own kind, and every pistol must still be on the wheel. Then ten more switches: the number of items
carried must not grow. PASS / FAIL per line, exit 0 = all passed; no shot fired, no save touched.
Port b101 must FAIL it (there the SO2 or the 1911 goes into the left hand of the .50 and items pile up), or it proves nothing.
"""
import re, sys, time

import dk_dc as D
import bridge_client as B
import vb_input as I

ROUNDS = 10               # switches counted after the warm-up round
ITEM = re.compile(r"(\*?)#(\d+) uid (-?\d+) class \d+ f2 0x[0-9A-F]+ \[(-?\d+)/(-?\d+)")
LEFT_BIT = 512            # the game's mark on the left gun's number


def lists(b):
    """holster.inv as {inventory: [(number, uid, rounds, magazine size, selected)]}"""
    out = {}
    for part in str(b.get("holster.inv")["holster.inv"]).split("|"):
        m = re.match(r"\s*inv(\d+)\(\d+\):", part)
        if m:
            out[int(m[1])] = [(int(x[2]), int(x[3]), int(x[4]), int(x[5]), bool(x[1])) for x in ITEM.finditer(part)]
    return out


def total(b):
    return sum(len(v) for v in lists(b).values())


def look(b, kind, pistols, where):
    inv = lists(b)
    left = inv.get(2, [])
    D.check(D.in_hand(b) == kind, "%s: the %s in hand: %s" % (where, D.NAMES.get(kind[1]), D.in_hand(b)))
    D.check(all(n & ~LEFT_BIT == kind[0] and mag == kind[1] for n, _, _, mag, _ in left),
            "%s: the hidden left gun is its own kind: %s" % (where, left))
    on_wheel = D.slices(b)
    D.check(all(p in on_wheel for p in pistols), "%s: every pistol is on the wheel: %s" % (where, [p for p in on_wheel if p[0] == D.PISTOL]))


def main():
    with B.Bridge(B.resolve("darknessrecomp.exe")) as b:
        try:
            print("DRK-066: the hidden left partner is a gun of the right gun's kind", flush=True)
            D.frame()
            fix = b.request("get pair.same").ok
            if b.request("get holster.place_ms").ok:
                b.set("holster.reset", "1")
                b.set("holster.place_ms", "0")     # a gun from the wheel waits for no holster here
            b.set("holster.want", "0") if D.in_hand(b) and D.in_hand(b)[0] else None
            time.sleep(D.SETTLE_S)
            for g in (D.FIFTY, D.SO2):
                b.set("give.select", "0")
                b.set("give.item", str(g))
                time.sleep(D.SETTLE_S)
            pistols = [k for k in D.slices(b) if k[0] == D.PISTOL]
            print("    carried: %s" % lists(b), flush=True)
            if len(pistols) < 3:
                D.check(False, "NOT TESTED: only %d kind(s) of pistol carried" % len(pistols))
                return
            for kind in pistols:                       # the warm-up round: a lone pistol gets the game's copy once
                if kind not in D.slices(b):
                    D.check(False, "first round: the %s left the wheel | %s" % (D.NAMES.get(kind[1]), lists(b)))
                    continue
                D.pick(b, kind)
                look(b, kind, pistols, "first round")
            before = total(b)
            for n in range(ROUNDS):
                kind = pistols[n % len(pistols)]
                if kind not in D.slices(b):
                    D.check(False, "switch %d: the %s left the wheel" % (n + 1, D.NAMES.get(kind[1])))
                    continue
                D.pick(b, kind)
                look(b, kind, pistols, "switch %d" % (n + 1))
            D.check(total(b) <= before, "%d switches later: %d items carried, %d before" % (ROUNDS, total(b), before))
            if fix:
                print("    pair.same %s, pair.copy %s, pair.left %s, pair.odd %s" % tuple(
                    D.num(b, "pair." + k) for k in ("same", "copy", "left", "odd")), flush=True)
                D.check(D.num(b, "pair.odd") == 0, "the game's pairing was called as it was read from the code")
        finally:
            if b.request("get holster.place_ms").ok:
                b.set("holster.place_ms", "10000")
            I.write(I.Input().mode(poses="pass", buttons="pass"))
    print("%d failed" % D.fails)
    return 1 if D.fails else 0


if __name__ == "__main__":
    sys.exit(main())
