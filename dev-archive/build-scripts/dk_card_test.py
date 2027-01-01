"""dk_card_test.py -- number test of dk_card.py on the made-up sample (no game).

  python dk_card_test.py
The sample is written by the SDK's dk_card_times_test (sdk-patches/26-card-times-per-pass/
sample-card-ledger.tsv and .card.tsv). Its times were chosen there, stretch by stretch, in hundredths
of a millisecond; the numbers below are those same times added up by hand, not by dk_card.py:
  frame 0, 8.80 ms: 0.50 swap | shadow 2.00 | 0.10 | main 3.00 | 0.40 across a hand-over |
                    main again 1.50 | resolve 0.25 | screen effect 1.00 | 0.05
  frame 1, 7.20 ms: 0.60 swap | shadow 2.20 | resolve 0.30 | main 4.00 | 0.10
"""
import contextlib
import io
import os
import sys
import tempfile

import dk_card

HERE = os.path.dirname(os.path.abspath(__file__))
SAMPLE = os.path.join(HERE, "..", "sdk-patches", "26-card-times-per-pass", "sample-card-ledger.tsv")
checks = failed = 0


def check(what, cond):
    global checks, failed
    checks += 1
    if not cond:
        failed += 1
        print("FAIL:", what)


def near(a, b):
    return abs(a - b) < 1e-6


def run(fn, *args):
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        code = fn(*args)
    return code, out.getvalue()


note, frames, info, stamps, sp = dk_card.load_both(SAMPLE)
check("the card file is found beside the ledger", dk_card.card_path_of("a.b.tsv") == "a.b.card.tsv" and dk_card.card_path_of("a") == "a.card.tsv")
check("17 stamps, mode 2, none dropped", len(stamps) == 17 and info["mode"] == 2 and info["dropped"] == 0)
check("two whole frames", dk_card.whole_frames(stamps) == [0, 1])
f0, f1 = sp[0], sp[1]
check("frame 0 is 8.80 ms", near(f0["total"], 8.80))
check("frame 1 is 7.20 ms", near(f1["total"], 7.20))
check("frame 0 shadow 2.00", near(f0["seq"][0][0], 2.00) and f0["seq"][0][1] == 1)
check("frame 0 main 4.50 over two command lists", near(f0["seq"][1][0], 4.50) and f0["seq"][1][1] == 2)
check("frame 0 resolve 0.25", near(f0["seq"][2][0], 0.25))
check("frame 0 screen effect 1.00", near(f0["seq"][3][0], 1.00))
check("frame 0 swap 0.50", near(f0["gaps"][dk_card.GAP_SWAP], 0.50))
check("frame 0 between passes 0.15", near(f0["gaps"][dk_card.GAP_INSIDE], 0.15))
check("frame 0 across hand-overs 0.40", near(f0["gaps"][dk_card.GAP_ACROSS], 0.40))
check("frame 1 shadow 2.20, resolve 0.30, main 4.00", near(f1["seq"][0][0], 2.20) and near(f1["seq"][1][0], 0.30) and near(f1["seq"][2][0], 4.00))
check("frame 1 gaps 0.60 and 0.10, none across", near(f1["gaps"][dk_card.GAP_SWAP], 0.60) and near(f1["gaps"][dk_card.GAP_INSIDE], 0.10) and dk_card.GAP_ACROSS not in f1["gaps"])
for f in (f0, f1):
    check("a frame's owners add up to its total", near(sum(v[0] for v in f["seq"].values()) + sum(f["gaps"].values()), f["total"]))
check("the stamps' records exist in the ledger", all(s.seq in frames[s.frame].by_seq for s in stamps if s.kind != "F"))
check("the ledger's record kinds match the stamps", frames[0].by_seq[2].kind == "R" and frames[0].by_seq[1].parts == 2)

totals = dk_card.kind_totals(frames, sp, {0, 1})
main_key = next(k for k in totals if k.startswith("scene"))
shadow_key = next(k for k in totals if k.startswith("depth-only"))
check("kinds: the main picture 8.50 ms over both frames, 900 draws", near(totals[main_key][2], 8.50) and totals[main_key][1] == 900)
check("kinds: the shadow map 4.20 ms", near(totals[shadow_key][2], 4.20))
check("kinds: everything adds up to 16.00 ms", near(sum(t[2] for t in totals.values()), 16.00))

code, text = run(dk_card.cmd_table, SAMPLE, [])
check("table runs", code == 0 and "the card 8.80 ms" in text and "(2 lists)" in text)
check("table: the main pass line shows 4.500 and 51.1 %", "   4.500  51.1" in text)
code, text = run(dk_card.cmd_table, SAMPLE, ["--frame", "1"])
check("table --frame 1", code == 0 and "the card 7.20 ms" in text)
code, text = run(dk_card.cmd_kinds, SAMPLE, [])
check("kinds runs: 8.00 ms a frame = 125.0 frames a second", code == 0 and "the card 8.00 ms a frame = 125.0 frames a second" in text)
check("kinds: the main picture is the first row", text.splitlines()[2].strip().startswith("4.250"))
code, text = run(dk_card.cmd_frames, dk_card.card_path_of(SAMPLE))
check("frames runs", code == 0 and "mean 8.000 ms, least 7.200, most 8.800" in text)

# A swaps-only file made here: the same frames with 0.20 ms less each, so the cost must read +0.200.
with tempfile.TemporaryDirectory() as tmp:
    lean = os.path.join(tmp, "lean.card.tsv")
    with open(lean, "w") as f:
        f.write("# dk card times v1\ttag lean\n# frequency\t10000000\n# mode\t1\n# dropped\t0\n")
        f.write("S\t0\tF\t0\t0\t1\t1000\nS\t1\tF\t1\t0\t2\t87000\nS\t2\tF\t2\t0\t3\t157000\n")
    code, text = run(dk_card.cmd_cost, lean, dk_card.card_path_of(SAMPLE))
    check("cost: +0.200 ms a frame", code == 0 and "the stamps cost +0.200 ms a frame (+2.6 %)" in text)
    # Stamps that run backwards are left out and said so; a dropped count is said so.
    bad = os.path.join(tmp, "bad.card.tsv")
    with open(bad, "w") as f:
        f.write("# frequency\t10000000\n# mode\t2\n# dropped\t4\n")
        f.write("S\t0\tF\t0\t0\t1\t5000\nS\t1\tB\t0\t0\t1\t4000\nS\t2\tE\t0\t0\t1\t9000\nS\t3\tF\t1\t0\t1\t10000\n")
    info_b, stamps_b = dk_card.load_card(bad)
    sp_b = dk_card.spans(info_b, stamps_b)
    check("backwards stamps are counted, not summed", sp_b[0]["backwards"] == 1 and near(sp_b[0]["total"], 0.6))
    code, text = run(dk_card.warn, info_b, sp_b)
    check("the warnings are printed", "4 stamps did not fit" in text and "1 stamps ran backwards" in text)
    # A file with no frequency gives zeros, not a crash.
    info_b["frequency"] = 0
    check("no frequency: zeros", dk_card.spans(info_b, stamps_b)[0]["total"] == 0.0)

print("%d checks, %d failed" % (checks, failed))
sys.exit(1 if failed else 0)
