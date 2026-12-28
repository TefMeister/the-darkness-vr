"""dk_regress.py -- did the newest build break an older thing? Every desk check of the port that runs in one level, one after the
other (the game bridge serves one caller, so never two at once), one line each at the end (2026-12-28).

    python dk_regress.py <build folder>                 all of them, about 6 min
    python dk_regress.py <build folder> dot still lean  only those named

In NY3_Mansion on the pretend headset, VR Bench on, no app open (dk_place.py ... --keep). dk_stairs.py needs NY1_Chinatown and is not in it.
The full output of each goes to <temp>/dk-regress/<name>.txt. Exit code 0 = all passed."""
import os
import re
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
B = "<build>"
CHECKS = [                                   # name, the commands (all must pass), what it guards
    ("moves", [["dk_moves_all.py", B, "g15", "g4", "g3"]], "Moves, fingers per key, pump and slide"),
    ("gunshapes", [["dk_gunshapes.py", B, "g15"]], "the gun's own shapes"),
    ("spheres", [["dk_spheres.py", B, "put"], ["dk_spheres.py", B, "check"], ["dk_spheres.py", B, "clear"]], "hand spheres"),
    ("limbs", [["dk_limbs.py", B, "put", "upper=25", "fore=25", "shoulder=20"], ["dk_limbs.py", B, "check"], ["dk_limbs.py", B, "clear"]], "arm lengths, shoulder"),
    ("solids", [["dk_solids.py", B]], "the body's and the world's shapes"),
    ("kick", [["dk_kick.py", B, "g15"]], "Timings: the kick, the held shot"),
    ("flash", [["dk_flash.py", B, "g15"]], "the muzzle flash"),
    ("lean", [["dk_lean.py", B]], "leaning and ducking"),
    ("dot", [["dk_dot.py", B]], "the red dot"),
    ("still", [["dk_still.py", "40"]], "the gun stays put in a still hand"),
]
LIMIT_S = 400


def main(argv):
    if not argv:
        sys.exit(__doc__)
    build, only = argv[0], argv[1:]
    out = os.path.join(tempfile.gettempdir(), "dk-regress")
    os.makedirs(out, exist_ok=True)
    todo = [c for c in CHECKS if not only or c[0] in only]
    if only and len(todo) != len(set(only)):
        sys.exit("known: " + " ".join(c[0] for c in CHECKS))
    res = []
    for name, cmds, what in todo:
        t0, text, bad = time.time(), "", []
        for cmd in cmds:
            try:
                r = subprocess.run([sys.executable, "-u", os.path.join(HERE, cmd[0])] + [build if a == B else a for a in cmd[1:]],
                                   cwd=HERE, capture_output=True, text=True, errors="replace", timeout=LIMIT_S)
                part, code = r.stdout + r.stderr, r.returncode
            except subprocess.TimeoutExpired as e:
                part, code = str(e.stdout or "") + "\nstill running after %d s" % LIMIT_S, 1
            text += "$ %s\n%s\n" % (" ".join(cmd), part)
            fails = [l.strip() for l in part.splitlines() if re.match(r"\s*FAIL\b", l)]
            if code or fails:
                bad += fails or [(part.strip().splitlines() or ["(prints nothing)"])[-1]]
        with open(os.path.join(out, name + ".txt"), "w", encoding="utf-8") as f:
            f.write(text)
        res.append((name, bad, text.count("  PASS")))
        print("%-4s %-10s %3d passed, %3.0f s  %s%s" % ("FAIL" if bad else "PASS", name, res[-1][2], time.time() - t0, what,
                                                        "".join("\n       " + b[:200] for b in bad[:4])), flush=True)
    print("%d of %d pass" % (sum(not b for _, b, _ in res), len(res)))
    return 0 if res and all(not b for _, b, _ in res) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
