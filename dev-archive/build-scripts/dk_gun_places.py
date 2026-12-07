"""dk_gun_places.py -- every gun into the right hand in turn, and where the game draws each one (DRK-027, 2026-12-07).

    python dk_gun_places.py [weapon numbers, default 13 4 14 9 10 21 20 1] [--wait 8]

For each weapon number (holster.inv's #number; give.set 2 first gives them all) it asks the game bridge to put it in
the right hand (holster.want, skipped when that number is already in hand), waits until the drawn right hand's gun has
settled (gunmodel.rel_n past 60 samples, then --wait seconds more), and prints one line: the number, gun.model_a, the
table's gun (gunmodel.gun / guns.gun), guns.placed, two.long, the live front grip (guns.grip_x/_y/_z, world units in
the right controller's right / back / up) and gunmodel.gun_text (port b079 and later: the whole learned place). The
pretend controllers must be held still meanwhile (dk_two.py or VR Bench's rest pose); nothing here moves them.
Why: on 2026-12-07 this was done by hand for one gun, with a give that had already drawn the gun and a want that then
put it away; the tool checks holster.inv's "*" first.
"""
import os, re, subprocess, sys, time

BRIDGE = os.path.join(os.path.expanduser("~"), "github-backups", "mcp-game-bridge-cubed", "tools", "bridge_cli.py")
DEFAULT_NUMBERS = ["13", "4", "14", "9", "10", "21", "20", "1"]
SETTLE_SAMPLES = 60          # gunmodel.rel_n past this = the place has been learned for about a second
SETTLE_TIMEOUT_S = 15.0      # give up waiting for a gun after this long
POLL_S = 0.5
READS = ["gun.model_a", "gunmodel.gun", "guns.gun", "guns.placed", "two.long", "guns.grip_x", "guns.grip_y",
         "guns.grip_z", "gunmodel.gun_text"]


def bridge(*words):
    r = subprocess.run([sys.executable, BRIDGE, "darknessrecomp.exe", *words], capture_output=True, text=True)
    return r.stdout.strip()


def value(name):
    got = bridge("get", name)
    return got.split("=", 1)[1].strip('"') if "=" in got else got


def in_hand():
    m = re.search(r"\*#(\d+)", value("holster.inv"))
    return m.group(1) if m else None


def main(argv):
    wait = 8.0
    if "--wait" in argv:
        i = argv.index("--wait")
        wait = float(argv[i + 1])
        argv = argv[:i] + argv[i + 2:]
    numbers = argv or DEFAULT_NUMBERS
    for n in numbers:
        if in_hand() != n:
            bridge("set", "holster.want", n)
        until = time.time() + SETTLE_TIMEOUT_S
        last_gun = None
        while time.time() < until:
            time.sleep(POLL_S)
            if in_hand() != n:
                continue
            gun = value("gunmodel.gun")
            try:
                samples = int(value("gunmodel.rel_n"))
            except ValueError:
                samples = 0
            if gun == last_gun and samples > SETTLE_SAMPLES:
                break
            last_gun = gun
        time.sleep(wait)
        print("#%s in hand=%s" % (n, in_hand()))
        for name in READS:
            print("   %s = %s" % (name, value(name)))
        sys.stdout.flush()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
