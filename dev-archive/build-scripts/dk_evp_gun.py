"""dk_evp_gun.py -- the pistol into Jackie's right hand for Enhanced VR Presence (2026-12-06, dk_evp_start.bat).

    python dk_evp_gun.py [weapon number, default 1 = the first pistol] [seconds to keep trying, default 40]

Asks through the game bridge (holster.want) until the right hand holds a gun (gun.model_a not 0): just after a level
starts the ask can come before Jackie's items exist, and is then let go by the game.
"""
import os, subprocess, sys, time

BRIDGE = os.path.join(os.path.expanduser("~"), "github-backups", "mcp-game-bridge-cubed", "tools", "bridge_cli.py")
ASK_EVERY_S = 3.0
KEEP_TRYING_S = 40.0     # how long to keep asking when no time is given
DEFAULT_WEAPON = "1"     # holster.want's number for the first pistol (0 = the bare hands, seen 2026-12-06)


def bridge(*words):
    r = subprocess.run([sys.executable, BRIDGE, "darknessrecomp.exe", *words], capture_output=True, text=True)
    return r.stdout.strip()


def main(argv):
    want, seconds = list(argv) + [DEFAULT_WEAPON, KEEP_TRYING_S][len(argv):]   # the weapon, then the seconds
    until = time.time() + float(seconds)
    while time.time() < until:
        got = bridge("get", "gun.model_a")
        if got.startswith("gun.model_a=") and got.split("=", 1)[1] not in ("0", ""):
            print("in the right hand:", got)
            return 0
        bridge("set", "holster.want", want)
        time.sleep(ASK_EVERY_S)
    print("no gun came into the right hand (gun.model_a stayed 0)")
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
