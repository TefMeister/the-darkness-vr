"""dk_body.py -- turn or move the pretend head and watch Jackie's body follow it (DRK-028, 2026-12-07).

    python dk_body.py <yaw> [x metres] [z metres] [seconds, default 3] [--every 0.15]

<yaw> is the simulator's own: RADIANS, positive = turned LEFT (measured 2026-12-07: "20" was 66 degrees left, 1.047
was 60 left); x is the room's right, z its back (OpenXR).

Puts the OpenXR Simulator's head at (x, 1.7, z) turned `yaw` degrees (the simulator's own sign), then prints the
body readouts through the game bridge every --every seconds: body.off (the head's turn off the body), body.turned (how
far the body turned by itself), body.game (the game's own yaw), body.view (where the picture looks: it must hold still
while the body turns), body.rx (the turn push), body.step_off (the neck's distance from where the body stands), and
body.text. The head stays where it was put. VR Bench on, the game in a level (dk_place.py --keep).
"""
import json, os, subprocess, sys, time

BRIDGE = os.path.join(os.path.expanduser("~"), "github-backups", "mcp-game-bridge-cubed", "tools", "bridge_cli.py")
HEAD_FILE = os.path.join(os.environ.get("LOCALAPPDATA", ""), "OpenXR-Simulator", "head_pose_command.json")
EYE_HEIGHT_M = 1.7
DEFAULT_EVERY_S = 0.15   # how often the readouts are printed when --every is not given
READS = ["body.off", "body.turned", "body.game", "body.view", "body.rx", "body.step_off"]


def bridge(*words):
    r = subprocess.run([sys.executable, BRIDGE, "darknessrecomp.exe", *words], capture_output=True, text=True)
    return r.stdout.strip()


def value(name):
    got = bridge("get", name)
    return got.split("=", 1)[1].strip('"') if "=" in got else "?"


def main(argv):
    every = DEFAULT_EVERY_S
    if "--every" in argv:
        i = argv.index("--every")
        every = float(argv[i + 1])
        argv = argv[:i] + argv[i + 2:]
    if not argv:
        sys.exit(__doc__)
    yaw = float(argv[0])
    x = float(argv[1]) if len(argv) > 1 else 0.0
    z = float(argv[2]) if len(argv) > 2 else 0.0
    secs = float(argv[3]) if len(argv) > 3 else 3.0
    with open(HEAD_FILE, "w") as f:
        json.dump({"x": x, "y": EYE_HEIGHT_M, "z": z, "yaw": yaw, "pitch": 0.0, "roll": 0.0}, f)
    t0 = time.time()
    print("head: yaw %.1f at x %.2f z %.2f" % (yaw, x, z))
    print("  t    " + "  ".join("%9s" % n.split(".")[1] for n in READS))
    last_text = None
    while time.time() - t0 < secs:
        vals = []
        for n in READS:
            v = value(n)
            try:
                vals.append("%9.2f" % float(v))
            except ValueError:
                vals.append("%9s" % v[:9])
        print("%5.2f  " % (time.time() - t0) + "  ".join(vals), flush=True)
        text = value("body.text")
        if text != last_text:
            print("       " + text, flush=True)
            last_text = text
        time.sleep(every)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
