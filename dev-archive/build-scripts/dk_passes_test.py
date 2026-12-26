"""dk_passes_test.py -- number test of dk_passes.py on the made-up sample ledger (no game).

  python dk_passes_test.py
The sample is written by the SDK's dk_pass_ledger_test (sdk-patches/23-pass-ledger/sample-ledger.tsv):
a shadow map (the same for both eyes), the main picture (the eye moves it, it reads the shadow map) and a
screen effect (it reads the frame so far).
"""
import contextlib
import io
import os
import sys

import dk_passes

HERE = os.path.dirname(os.path.abspath(__file__))
SAMPLE = os.path.join(HERE, "..", "sdk-patches", "23-pass-ledger", "sample-ledger.tsv")
checks = failed = 0


def check(what, cond):
    global checks, failed
    checks += 1
    if not cond:
        failed += 1
        print("FAIL:", what)


def run(fn, *args):
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        fn(*args)
    return out.getvalue()


note, frames = dk_passes.load(SAMPLE)
check("two frames", len(frames) == 2 and frames[0].eye == 0 and frames[1].eye == 1)
check("five records each", all(len(f.recs) == 5 for f in frames))
check("the main pass reads six textures", len(frames[0].recs[2].reads) == 6)
check("kinds", [dk_passes.kind_of(r).split()[0] for r in frames[0].recs] == ["depth-only", "resolve", "scene", "resolve", "screen"])
check("one pair", len(dk_passes.pairs_of(frames)) == 1)

eyes = run(dk_passes.cmd_eyes, SAMPLE, [])
check("the shadow map is the same for both eyes", "depth-only 1024x1024           SAME FOR BOTH EYES" in eyes)
check("the eye moves the main picture", "scene 1280x720                 eye moves the shapes" in eyes)
check("the screen effect differs in its pixel constants", "same shapes, pixel constants differ" in eyes)
check("the wasted part is counted", "40 draws, 4.00 ms of the pair's 25.60 ms (16%)" in eyes)

reads = run(dk_passes.cmd_reads, SAMPLE, [])
check("the main pass reads the shadow map", "pass 2 (scene 1280x720, 120 draws) reads 1024x1024" in reads and "depth of pass 0" in reads)
check("the effect reads the frame so far", "pass 4 (screen rectangles 1280x720, 1 draws)" in reads and "colour of pass 2" in reads)

table = run(dk_passes.cmd_table, SAMPLE, ["--frame", "1"])
check("the table names the frame", "frame 1 eye 1 serial 7" in table and "passes 3, resolves 2, draws 161" in table)

same = run(dk_passes.cmd_compare, SAMPLE, SAMPLE)
check("a ledger compared with itself has nothing odd", "0 records without a partner" in same)

# A ledger with one pass taken out: compare names it.
cut = os.path.join(os.environ.get("TEMP", HERE), "dk_passes_test_cut.tsv")
with open(SAMPLE, encoding="utf-8") as f:
    lines = [l for l in f if not (l.startswith("P\t0\t0\t") or l.startswith("P\t1\t0\t"))]
with open(cut, "w", encoding="utf-8", newline="") as f:
    f.writelines(lines)
try:
    diff = run(dk_passes.cmd_compare, SAMPLE, cut)
    check("compare names the pass only one of them has", "only in A: seq 0 depth-only 1024x1024, 40 draws" in diff)
    check("and counts it", "1 records without a partner" in diff)
    check("the missing kind shows as a gain for A", "depth-only 1024x1024                  1     40    4.000        0      0    0.000     +4.000" in diff)
finally:
    os.remove(cut)

print("%d checks, %d failed" % (checks, failed))
sys.exit(1 if failed else 0)
