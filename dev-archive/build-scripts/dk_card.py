"""dk_card.py -- the graphics card's own time per pass (SDK patch 26), read beside the pass ledger.

  python dk_card.py arm <ledger path> [--frames 4] [--tag street] [--mode 2] [--wait 60]
        ask the running game for the next frames WITH the card's time stamps; waits for both files
        (mode 2: every pass and resolve; mode 1: only the swaps, the measure of what mode 2 costs)
  python dk_card.py table <ledger .tsv> [--frame N]   every pass and resolve of one frame, in order,
                                                      with the card's time beside the drawing thread's
  python dk_card.py kinds <ledger .tsv> [--top 12]    the card's time per kind of pass, a frame's mean,
                                                      the most expensive first
  python dk_card.py frames <card .tsv>                what each frame cost the card as a whole
  python dk_card.py cost <card .tsv mode 1> <card .tsv mode 2>    what the stamps themselves cost

The card file of a ledger "<name>.tsv" is "<name>.card.tsv". The game must have been started with
DK_PASS_LEDGER=<ledger path>. Nothing here starts or touches a game except `arm`, which only writes
the small request file the game looks for. Game-free: works for any game built on the same SDK.

How a time is found: the card stamps its own clock where a pass starts (B) and stops (E), at each
resolve (R) and at each swap (F). The time from one stamp to the next belongs to whatever the first
stamp opened: a pass, a resolve, or (after an E) a gap. A gap inside one hand-over to the card is
work between passes (uploads, copies); a gap ACROSS two hand-overs also holds any time the card sat
waiting for the drawing thread. After an F it is the swap's own work and the frame's start.
"""
import os
import sys
import time

import dk_passes

GAP_SWAP = "swap and the frame's start"
GAP_INSIDE = "between passes, one hand-over"
GAP_ACROSS = "between hand-overs (card may wait)"
ARM_SETTLE_S = 0.3   # after the files appear: let the game finish writing them
CARD_LAG_S = 20.0    # the card file comes a few frames after the ledger


class Stamp:
    pass


def card_path_of(ledger_path):
    base = ledger_path[:-4] if ledger_path.endswith(".tsv") else ledger_path
    return base + ".card.tsv"


def load_card(path):
    """-> (info dict, list of stamps in slot order)."""
    info = {"frequency": 0, "mode": 0, "dropped": 0, "note": ""}
    stamps = []
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            p = line.rstrip("\r\n").split("\t")
            if p[0].startswith("# dk card times"):
                info["note"] = " ".join(p[1:])
            elif p[0] in ("# frequency", "# mode", "# dropped"):
                info[p[0][2:]] = int(p[1])
            elif p[0] == "S":
                s = Stamp()
                s.slot, s.kind, s.frame, s.seq = int(p[1]), p[2], int(p[3]), int(p[4])
                s.submission, s.ticks = int(p[5]), int(p[6])
                stamps.append(s)
    stamps.sort(key=lambda s: s.slot)
    return info, stamps


def spans(info, stamps):
    """-> {frame: {"total": ms, "seq": {seq: [ms, parts]}, "gaps": {name: ms}, "backwards": n}}.

    Every stretch between two neighbouring stamps is given to exactly one owner, so a frame's owners
    add up to its total (the F stamp of the frame to the F stamp of the next)."""
    per_ms = 1000.0 / info["frequency"] if info["frequency"] else 0.0
    frames = {}
    for a, b in zip(stamps, stamps[1:]):
        fr = frames.setdefault(a.frame, {"total": 0.0, "seq": {}, "gaps": {}, "backwards": 0})
        if b.ticks < a.ticks:
            fr["backwards"] += 1
            continue
        ms = (b.ticks - a.ticks) * per_ms
        fr["total"] += ms
        if a.kind in ("B", "R"):
            own = fr["seq"].setdefault(a.seq, [0.0, 0])
            own[0] += ms
            own[1] += 1
        else:
            name = GAP_SWAP if a.kind == "F" else (GAP_ACROSS if b.submission != a.submission else GAP_INSIDE)
            fr["gaps"][name] = fr["gaps"].get(name, 0.0) + ms
    return frames


def whole_frames(stamps):
    """Frames that have both their own F stamp and the next one's."""
    have = {s.frame for s in stamps if s.kind == "F"}
    return sorted(f for f in have if f + 1 in have)


def load_both(ledger_path):
    note, frames = dk_passes.load(ledger_path)
    info, stamps = load_card(card_path_of(ledger_path))
    return note, frames, info, stamps, spans(info, stamps)


def warn(info, fr_spans):
    if info["dropped"]:
        print("!! %d stamps did not fit: the last frames are not whole" % info["dropped"])
    back = sum(f["backwards"] for f in fr_spans.values())
    if back:
        print("!! %d stamps ran backwards and were left out: do not trust this file" % back)


def cmd_table(path, args):
    note, frames, info, stamps, sp = load_both(path)
    fr = dk_passes.pick(frames, args)
    mine = sp.get(fr.index, {"total": 0.0, "seq": {}, "gaps": {}, "backwards": 0})
    total = mine["total"]
    print("%s | frame %d eye %d | the card %.2f ms, the drawing thread %.2f ms | stamps %d, mode %d"
          % (note, fr.index, fr.eye, total, fr.ms, len(stamps), info["mode"]))
    warn(info, sp)
    print("%4s %8s %5s %8s %6s %8s  %-30s %s" % ("seq", "card ms", "%", "thread", "draws", "vertices", "what (a guess)", "targets"))
    for r in fr.recs:
        ms, parts = mine["seq"].get(r.seq, [0.0, 0])
        share = 100.0 * ms / total if total else 0.0
        if r.kind == "R":
            print("%4d %8.3f %5.1f %8s %6s %8s  %s" % (r.seq, ms, share, "", "", "", dk_passes.kind_of(r)))
        else:
            print("%4d %8.3f %5.1f %8.3f %6d %8d  %-30s %s%s" % (r.seq, ms, share, r.ms, r.draws, r.vertices, dk_passes.kind_of(r), dk_passes.targets(r),
                                                                  "  (%d lists)" % parts if parts > 1 else ""))
    for name in (GAP_SWAP, GAP_INSIDE, GAP_ACROSS):
        ms = mine["gaps"].get(name, 0.0)
        print("%4s %8.3f %5.1f  %s" % ("", ms, 100.0 * ms / total if total else 0.0, name))
    return 0


def kind_totals(frames, sp, which):
    """-> ({kind name: [passes, draws, card ms, thread ms]} summed over the frames in `which`, n frames)."""
    out = {}
    for fr in frames:
        if fr.index not in which:
            continue
        mine = sp.get(fr.index)
        if mine is None:
            continue
        for r in fr.recs:
            ms = mine["seq"].get(r.seq, [0.0, 0])[0]
            t = out.setdefault(dk_passes.kind_of(r) + " " + dk_passes.targets(r) if r.kind == "P" else dk_passes.kind_of(r), [0, 0, 0.0, 0.0])
            t[0] += 1
            t[1] += r.draws
            t[2] += ms
            t[3] += r.ms
        for name, ms in mine["gaps"].items():
            t = out.setdefault(name, [0, 0, 0.0, 0.0])
            t[2] += ms
    return out


def cmd_kinds(path, args):
    note, frames, info, stamps, sp = load_both(path)
    top = int(args[args.index("--top") + 1]) if "--top" in args else 12
    which = set(whole_frames(stamps))
    n = len(which)
    if not n:
        print("no whole frame in the card file")
        return 1
    totals = kind_totals(frames, sp, which)
    card_total = sum(sp[f]["total"] for f in which) / n
    print("%s | %d whole frames | the card %.2f ms a frame = %.1f frames a second if the card were the only limit"
          % (note, n, card_total, 1000.0 / card_total if card_total else 0.0))
    warn(info, sp)
    print("%8s %5s %7s %7s %8s  %s" % ("card ms", "%", "passes", "draws", "thread", "kind of pass (a guess) and its targets"))
    rows = sorted(totals.items(), key=lambda kv: -kv[1][2])
    for name, t in rows[:top]:
        print("%8.3f %5.1f %7.1f %7.0f %8.3f  %s" % (t[2] / n, 100.0 * t[2] / n / card_total if card_total else 0.0, t[0] / n, t[1] / n, t[3] / n, name))
    rest = sum(t[2] for _, t in rows[top:]) / n
    if len(rows) > top:
        print("%8.3f %5.1f  %d more kinds" % (rest, 100.0 * rest / card_total if card_total else 0.0, len(rows) - top))
    return 0


def frame_ms(path):
    info, stamps = load_card(path)
    sp = spans(info, stamps)
    return info, [sp[f]["total"] for f in whole_frames(stamps)]


def cmd_frames(path):
    info, ms = frame_ms(path)
    if not ms:
        print("no whole frame in the card file")
        return 1
    mean = sum(ms) / len(ms)
    print("%s | mode %d | %d whole frames | mean %.3f ms, least %.3f, most %.3f" % (info["note"], info["mode"], len(ms), mean, min(ms), max(ms)))
    print(" ".join("%.2f" % m for m in ms))
    return 0


def cmd_cost(a_path, b_path):
    (ia, a), (ib, b) = frame_ms(a_path), frame_ms(b_path)
    if not a or not b:
        print("a file has no whole frame")
        return 1
    ma, mb = sum(a) / len(a), sum(b) / len(b)
    print("mode %d: %d frames, mean %.3f ms (%.3f to %.3f)" % (ia["mode"], len(a), ma, min(a), max(a)))
    print("mode %d: %d frames, mean %.3f ms (%.3f to %.3f)" % (ib["mode"], len(b), mb, min(b), max(b)))
    spread = max(max(a) - min(a), max(b) - min(b))
    print("the stamps cost %+.3f ms a frame (%+.1f %%); the frames themselves differ by up to %.3f ms, so anything smaller than that is not told apart"
          % (mb - ma, 100.0 * (mb - ma) / ma if ma else 0.0, spread))
    return 0


def cmd_arm(path, args):
    frames = int(args[args.index("--frames") + 1]) if "--frames" in args else 4
    tag = args[args.index("--tag") + 1] if "--tag" in args else "card"
    mode = int(args[args.index("--mode") + 1]) if "--mode" in args else 2
    wait = float(args[args.index("--wait") + 1]) if "--wait" in args else dk_passes.ARM_WAIT_S
    out = "%s.%s.tsv" % (path, tag)
    card = card_path_of(out)
    for old in (out, card):
        if os.path.exists(old):
            os.remove(old)
    with open(path + ".go", "w") as f:
        f.write("%d 0 %s %d" % (frames, tag, mode))
    end = time.time() + wait
    while time.time() < end:
        if os.path.exists(out) and not os.path.exists(path + ".go"):
            card_end = time.time() + CARD_LAG_S
            while time.time() < card_end and not os.path.exists(card):
                time.sleep(dk_passes.ARM_POLL_S)
            time.sleep(ARM_SETTLE_S)
            print(out)
            if not os.path.exists(card):
                print("NO CARD FILE in %.0f s: is the drawing layer built with SDK patch 26? (the log says 'card times')" % CARD_LAG_S)
                return 1
            print(card)
            return 0
        time.sleep(dk_passes.ARM_POLL_S)
    print("NOT WRITTEN in %.0f s: is the game running with DK_PASS_LEDGER=%s and drawing frames?" % (wait, path))
    return 1


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    cmd, rest = argv[1], argv[3:]
    if cmd == "arm":
        return cmd_arm(argv[2], rest)
    if cmd == "table":
        return cmd_table(argv[2], rest)
    if cmd == "kinds":
        return cmd_kinds(argv[2], rest)
    if cmd == "frames":
        return cmd_frames(argv[2])
    if cmd == "cost" and len(argv) > 3:
        return cmd_cost(argv[2], argv[3])
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv) or 0)
