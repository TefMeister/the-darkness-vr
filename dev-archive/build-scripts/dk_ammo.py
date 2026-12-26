"""dk_ammo.py -- spare magazines for every long gun in the running game, and a look at what Jackie carries (2026-12-26).

    python dk_ammo.py [rounds, default 3] [--all]

The game must be in a level (headset or pretend headset). Each round gives the five long guns once more as the game's
giveall does (give.select 0): a gun already carried gets one spare magazine (KNOWN.md, 2026-12-23). --all gives the
whole table of 14 instead (a second pistol of a kind goes to the left hand's list). Waits for give.waiting 0 between
rounds. Then prints holster.inv and the powers switch's last line (give.powers_text, DRK-068). No save touched.
"""
import os, sys, time

sys.path.insert(0, os.path.expanduser("~/github-backups/mcp-game-bridge-cubed/server"))
import bridge_client as B

WAIT_S, POLL_S = 30.0, 0.5


def val(b, name):
    return b.get(name)[name]


def settle(b):
    end = time.time() + WAIT_S
    time.sleep(POLL_S)
    while time.time() < end and int(val(b, "give.waiting")) > 0:
        time.sleep(POLL_S)
    return int(val(b, "give.waiting")) == 0


def main(argv):
    rounds = next((int(a) for a in argv if a.isdigit()), 3)
    which = 2 if "--all" in argv else 1
    with B.Bridge(B.resolve("darknessrecomp.exe")) as b:
        b.set("give.select", 0)
        for r in range(rounds):
            b.set("give.set", which)
            ok = settle(b)
            print("round %d: %s | %s" % (r + 1, "given" if ok else "STILL WAITING", val(b, "give.text")), flush=True)
        for part in str(val(b, "holster.inv")).split("|"):
            print(part.strip())
        print("powers:", val(b, "give.powers"), "|", val(b, "give.powers_text"))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
