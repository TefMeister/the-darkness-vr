"""dk_heat_cap.py -- what does a limit on the fast cores' clock speed do to the heat and to the frame rate? (F-758, 2027-01-01)

    python dk_heat_cap.py 0 4800 4400 4000 0 [--settle 20] [--window 40]

A level on the pretend headset, the game standing still. For each number in turn: Windows' own "maximum processor
frequency" for the fast cores (power setting PROCFREQMAX1, megahertz; 0 = no limit) is set on the power plan in use,
the chip gets --settle seconds to warm up or cool down, then dk_heat.py's window is read: watts, the hottest core,
the share of the time at 95 degrees or more, the clock, the load, eye pairs a second.
What the setting was before is read first and ALWAYS put back at the end, also when the script is stopped or fails.
Nothing else of the PC is touched; no administrator rights are needed for the plan in use.
"""
import re
import subprocess
import sys
import time

import dk_heat as H
import dk_kick as K

SETTING = "75b0ae3f-bce0-45a7-8c89-c9611c25e101"   # PROCFREQMAX1: the fast cores on a chip with two kinds of core
SETTLE_S, WINDOW_S = 20.0, 40.0


def get():
    out = subprocess.run(["powercfg", "/qh", "scheme_current", "sub_processor", SETTING], capture_output=True, text=True).stdout
    m = re.search(r"Current AC Power Setting Index: 0x([0-9a-fA-F]+)", out)
    if not m:
        sys.exit("the setting cannot be read on this PC:\n" + out[:400])
    return int(m.group(1), 16)


def put(mhz):
    for cmd in (["powercfg", "/setacvalueindex", "scheme_current", "sub_processor", SETTING, str(mhz)],
                ["powercfg", "/setactive", "scheme_current"]):
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode != 0:
            raise RuntimeError("powercfg said: " + (r.stdout + r.stderr).strip()[:300])


def main(argv):
    flags = {i + 1 for i, a in enumerate(argv) if a.startswith("--")}   # a flag's own number is not a limit
    caps = [int(a) for i, a in enumerate(argv) if a.isdigit() and i not in flags]
    if not caps:
        sys.exit(__doc__)
    settle = float(argv[argv.index("--settle") + 1]) if "--settle" in argv else SETTLE_S
    secs = float(argv[argv.index("--window") + 1]) if "--window" in argv else WINDOW_S
    before = get()
    print("the limit before: %d MHz (0 = none)" % before, flush=True)
    try:
        for mhz in caps:
            put(mhz)
            time.sleep(settle)
            H.show("limit %d" % mhz if mhz else "no limit", H.window(secs, K))
            K.hang_up()
    finally:
        put(before)
        print("the limit is back at %d MHz: reads %d" % (before, get()), flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
