"""dk_own.py -- are the hands still fed to Jackie's own body after a head turn, a run, a crouch? (DC-005 / DC-006, 2026-12-24)

    python dk_own.py            the game in a level on the pretend headset (dk_place.py --keep), about 30 s

After each step one line: how many hand solves wrote a target (ik.set), how many picks were refused (ik.own_refused), and how far
the picked body's shoulders are from the camera (ik.dist: on the ground plan / below). Refused climbing or set standing still =
the hands are not fed there. The head and the controllers are put back at the end."""
import json, math, os, re, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.expanduser("~/github-backups/mcp-game-bridge-cubed/server"))
import dk_parts as P
import vb_input as I, vb_settings as S
import bridge_client as B
HEAD = os.path.join(os.environ.get("LOCALAPPDATA", ""), "OpenXR-Simulator", "head_pose_command.json")
RUN_S = 0.6


def head(yaw=0.0, pitch=0.0, y=1.7):
    with open(HEAD, "w") as f:
        json.dump({"x": 0.0, "y": y, "z": 0.0, "yaw": yaw, "pitch": pitch, "roll": 0.0}, f)


def hands(stick=(0.0, 0.0), rstick=(0.0, 0.0), poses="pass"):
    inp = I.Input().mode(poses=poses, buttons="set")
    inp.hand(S.HAND_LEFT, stick=stick)
    inp.hand(S.HAND_RIGHT, stick=rstick)
    I.write(inp)


def look(b, what, secs=2.0):
    a = b.get("ik.set", "ik.own_refused", "ik.calls")
    time.sleep(secs)
    c = b.get("ik.set", "ik.own_refused", "ik.calls", "ik.player", "ik.dist")
    d = {k: int(float(c[k])) - int(float(a[k])) for k in ("ik.set", "ik.own_refused", "ik.calls")}
    m = re.search(r"%08X:[^)]*\)" % int(float(c["ik.player"])), str(c["ik.dist"])) if float(c["ik.player"]) else None
    print("%-26s in %.0f s: set +%d, refused +%d of %d calls | player %s" % (what, secs, d["ik.set"], d["ik.own_refused"], d["ik.calls"], m.group(0) if m else c["ik.player"]), flush=True)


def main():
    with B.Bridge(B.resolve("darknessrecomp.exe")) as b:
        try:
            head(); hands(); time.sleep(1.0)
            look(b, "standing")
            head(yaw=math.pi); look(b, "head turned right round", 1.0); look(b, "  ... 1 s later")
            head(); look(b, "head turned back", 1.0); look(b, "  ... 1 s later")
            head(pitch=-1.2); look(b, "head far down or up (-1.2)"); head(pitch=1.2); look(b, "the other way (1.2)"); head()
            time.sleep(1.0)
            hands(rstick=(0.0, -1.0)); time.sleep(0.5); hands(); look(b, "crouched")
            hands(rstick=(0.0, -1.0)); time.sleep(0.5); hands(); look(b, "standing up")
            # kneeling and the jump come BEFORE the runs: the runs can still end in the water, and nothing after that counts
            head(y=1.1); look(b, "head at 1.1 m (kneeling)"); head(); look(b, "standing again")
            hands(rstick=(0.0, 1.0)); time.sleep(0.4); hands(); look(b, "a jump", 1.5)
            # 2026-12-24: short runs only. Three seconds forward in NY3_Mansion goes off the pier: Jackie drowns, the camera
            # leaves him and every number after it says nothing.
            for n in range(4):
                hands(stick=(0.0, 1.0)); look(b, "running forward %d" % (n + 1), RUN_S)
                hands(stick=(0.0, -1.0)); look(b, "running back %d" % (n + 1), RUN_S)
            hands(); time.sleep(0.5); look(b, "standing at the end")
        finally:
            head(); I.write(I.Input().mode(poses="pass", buttons="pass"))


if __name__ == "__main__":
    main()
