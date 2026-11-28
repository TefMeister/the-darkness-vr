"""dk_snake_seq.py -- one unbroken ride: the left trigger held through every step (DRK-019, 2026-11-28).

  python dk_snake_seq.py <secs>:<lx>,<ly>,<rx>,<ry> [<secs>:...] ...
Each step holds the sticks for its seconds with the left trigger fully pulled; at the end everything is let go.
Prints the time each step begins.
"""
import os, sys, time
sys.path.insert(0, os.path.expanduser("~/github-backups/_lanes-next-wt/plugins/lanes/tools/vrbench"))
import vb_input as I, vb_settings as S

REWRITE_S = 0.1   # the input file is written again this often, so VR Bench never takes it as one stale file


def put(l, r, lt):
    inp = I.Input().mode(poses="pass", buttons="set")
    inp.hand(S.HAND_LEFT, stick=l, trigger=lt)
    inp.hand(S.HAND_RIGHT, stick=r, trigger=0.0)
    I.write(inp)


for step in sys.argv[1:]:
    secs, nums = step.split(":")
    v = [float(x) for x in nums.split(",")]
    print(time.strftime("%H:%M:%S"), "step", step, flush=True)
    end = time.time() + float(secs)
    while time.time() < end:
        put(v[0:2], v[2:4], 1.0)
        time.sleep(REWRITE_S)
put([0.0, 0.0], [0.0, 0.0], 0.0)
print(time.strftime("%H:%M:%S"), "let go", flush=True)
