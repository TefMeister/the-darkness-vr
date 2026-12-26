"""dk_passes.py -- read a pass ledger (SDK patch 23, DK_PASS_LEDGER): one frame taken apart into passes.

  python dk_passes.py arm <ledger path> [--frames 4] [--draws] [--tag daylight] [--wait 60]
        ask the running game for the next frames; waits for the file and prints its name
  python dk_passes.py table <file> [--frame N]      every pass and resolve of one frame, in order
  python dk_passes.py eyes <file>                   left frame against right frame of one pair:
                                                    which passes do not depend on the eye
  python dk_passes.py reads <file> [--frame N]      which passes read a picture made earlier in the frame
  python dk_passes.py compare <file a> <file b>     two ledgers (daylight against dark): what one has
                                                    that the other has not

The game must have been started with DK_PASS_LEDGER=<ledger path>. Nothing here starts or touches a game
except `arm`, which only writes the small request file the game looks for.
Game-free: the reading commands work on any ledger file, from any game built on the same SDK.
"""
import difflib
import os
import sys
import time

VTE_XY_DONE = 0x100      # PA_CL_VTE_CNTL: positions already divided by w
VTE_VIEWPORT = 0x0F      # any of the x / y viewport scale and offset switches
ARM_WAIT_S = 60.0        # how long `arm` waits for the game to write the ledger
ARM_POLL_S = 0.25        # how often it looks
ARM_SETTLE_S = 0.3       # after the file appears: let the game finish writing it


class Rec:
    pass


def load(path):
    frames = []
    note = ""
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            p = line.rstrip("\r\n").split("\t")
            if p[0].startswith("# dk pass ledger"):
                note = " ".join(p[1:])
                continue
            if not p[0] or p[0].startswith("#"):
                continue
            k = p[0]
            if k == "F":
                fr = Rec()
                fr.index, fr.eye, fr.serial, fr.ms = int(p[1]), int(p[2]), int(p[3]), float(p[4])
                fr.dropped = int(p[6])
                fr.recs, fr.draw_lines, fr.by_seq = [], [], {}
                frames.append(fr)
            elif k == "P":
                r = Rec()
                r.kind, r.seq, r.ms, r.draws, r.vertices = "P", int(p[2]), float(p[3]), int(p[4]), int(p[5])
                r.pitch, r.msaa, r.depth_only = int(p[6]), int(p[7]), p[8] == "1"
                r.depth_key = int(p[9], 16)
                r.colours = [int(x, 16) for x in p[10:14]]
                r.view = (int(p[14]), int(p[15]))
                r.views = int(p[16])
                r.vs_const, r.ps_const, r.shaders = p[17], p[18], p[19]
                r.n_vs, r.n_ps = int(p[20]), int(p[21])
                r.vte_and, r.vte_or = int(p[22], 16), int(p[23], 16)
                r.parts, r.reads_dropped = int(p[24]), int(p[26])
                r.reads = []
                frames[int(p[1])].recs.append(r)
                frames[int(p[1])].by_seq[r.seq] = r
            elif k == "R":
                r = Rec()
                r.kind, r.seq, r.ms, r.draws = "R", int(p[2]), 0.0, 0
                r.source, r.base, r.source_format = p[3], int(p[4]), int(p[5])
                r.size = (int(p[6]), int(p[7]))
                r.dest, r.dest_length, r.dest_format = int(p[8], 16), int(p[9]), int(p[10])
                r.copies, r.clears_colour, r.clears_depth = p[11] == "1", p[12] == "1", p[13] == "1"
                frames[int(p[1])].recs.append(r)
                frames[int(p[1])].by_seq[r.seq] = r
            elif k == "T":
                t = Rec()
                t.address, t.size, t.format = int(p[3], 16), (int(p[4]), int(p[5])), int(p[6])
                t.resolve_seq, t.older = int(p[7]), p[8] == "1"
                owner = frames[int(p[1])].by_seq.get(int(p[2]))
                if owner is not None:
                    owner.reads.append(t)
            elif k == "D":
                frames[int(p[1])].draw_lines.append(p[2:])
    return note, frames


def targets(r):
    """The pass's render targets as short text: depth and colour formats with their EDRAM base."""
    out = []
    if r.depth_key & 0x80000000:
        out.append("d%u@%u" % ((r.depth_key >> 16) & 0x7FFF, r.depth_key & 0xFFFF))
    for i, c in enumerate(r.colours):
        if c & 0x80000000:
            out.append("c%u:%u@%u" % (i, (c >> 16) & 0x7FFF, c & 0xFFFF))
    return " ".join(out) or "none"


def kind_of(r):
    """A guess at what a pass is, from numbers alone. A hint for the reader, never a proof."""
    if r.kind == "R":
        what = [w for w, on in (("copy", r.copies), ("clear-colour", r.clears_colour),
                                ("clear-depth", r.clears_depth)) if on]
        return "resolve %s %s %ux%u" % (r.source, "+".join(what) or "nothing", r.size[0], r.size[1])
    rect = r.draws > 0 and ((r.vte_and & VTE_XY_DONE) != 0 or (r.vte_or & VTE_VIEWPORT) == 0)
    if r.depth_only:
        return "depth-only %ux%u" % r.view
    if rect:
        return "screen rectangles %ux%u" % r.view
    return "scene %ux%u" % r.view


def signature(r):
    """What makes a pass 'the same pass' in another frame: its kind and targets, not its numbers."""
    if r.kind == "R":
        return ("R", r.source, r.size, r.dest_format, r.copies)
    fmts = tuple((c >> 16) & 0x7FFF if c & 0x80000000 else -1 for c in r.colours)
    return ("P", r.depth_only, r.pitch, r.msaa, r.view, bool(r.depth_key & 0x80000000), fmts)


def pick(frames, args):
    n = int(args[args.index("--frame") + 1]) if "--frame" in args else 0
    return frames[n]


def cmd_table(path, args):
    note, frames = load(path)
    fr = pick(frames, args)
    print("%s | frame %d eye %d serial %d | %.2f ms on the drawing thread | %d frames in the file"
          % (note, fr.index, fr.eye, fr.serial, fr.ms, len(frames)))
    if fr.dropped:
        print("!! %d records did not fit and are missing" % fr.dropped)
    print("%4s %7s %5s %6s %8s  %-30s %-26s %s" % ("seq", "ms", "%", "draws", "vertices", "what (a guess)", "targets", "reads"))
    for r in fr.recs:
        share = 100.0 * r.ms / fr.ms if fr.ms else 0.0
        if r.kind == "R":
            print("%4d %7s %5s %6s %8s  %-30s -> 0x%08X fmt %u" % (r.seq, "", "", "", "", kind_of(r), r.dest, r.dest_format))
            continue
        reads = ["seq%d" % t.resolve_seq for t in r.reads if t.resolve_seq >= 0]
        older = sum(1 for t in r.reads if t.older)
        extra = (" ".join(reads) + (" +%d older" % older if older else "")).strip()
        print("%4d %7.3f %5.1f %6d %8d  %-30s %-26s %s" % (r.seq, r.ms, share, r.draws, r.vertices, kind_of(r), targets(r), extra))
    passes = [r for r in fr.recs if r.kind == "P"]
    inside = sum(r.ms for r in passes)
    print("passes %d, resolves %d, draws %d, %.2f ms inside passes (%.0f%% of the frame)"
          % (len(passes), len(fr.recs) - len(passes), sum(r.draws for r in passes), inside,
             100.0 * inside / fr.ms if fr.ms else 0.0))


def pairs_of(frames):
    """Left and right frames of one pair: same serial, eyes 0 and 1; else neighbours."""
    by = {}
    for fr in frames:
        by.setdefault(fr.serial, {})[fr.eye] = fr
    out = [(v[0], v[1]) for v in by.values() if 0 in v and 1 in v]
    if not out:
        out = [(frames[i], frames[i + 1]) for i in range(0, len(frames) - 1, 2)]
    return out


def align(a, b):
    sa, sb = [signature(r) for r in a], [signature(r) for r in b]
    m = difflib.SequenceMatcher(None, sa, sb, autojunk=False)
    out = []
    for op, i1, i2, j1, j2 in m.get_opcodes():
        if op == "equal":
            out += [(a[i1 + k], b[j1 + k]) for k in range(i2 - i1)]
        else:
            out += [(r, None) for r in a[i1:i2]] + [(None, r) for r in b[j1:j2]]
    return out


def verdict(l, r):
    if l.draws != r.draws or l.shaders != r.shaders:
        return "DIFFERENT DRAWS"
    if l.vs_const == r.vs_const and l.ps_const == r.ps_const:
        return "SAME FOR BOTH EYES"
    if l.vs_const == r.vs_const:
        return "same shapes, pixel constants differ"
    if l.ps_const == r.ps_const:
        return "eye moves the shapes"
    return "eye moves shapes and pixel constants"


def cmd_eyes(path, args):
    note, frames = load(path)
    pairs = pairs_of(frames)
    if not pairs:
        print("no left and right frame of one pair in this file (%d frames)" % len(frames))
        return 1
    print(note)
    for left, right in pairs:
        print("pair serial %d: left frame %d (%.2f ms), right frame %d (%.2f ms)"
              % (left.serial, left.index, left.ms, right.index, right.ms))
        print("%4s %4s %7s %7s %6s  %-30s %s" % ("L", "R", "L ms", "R ms", "draws", "what (a guess)", "verdict"))
        twice_ms, twice_draws, unmatched = 0.0, 0, 0
        for l, r in align(left.recs, right.recs):
            if l is None or r is None:
                unmatched += 1
                one = l or r
                print("%4s %4s %7s %7s %6d  %-30s ONLY IN THE %s FRAME"
                      % (l.seq if l else "-", r.seq if r else "-", "", "", one.draws, kind_of(one), "LEFT" if l else "RIGHT"))
                continue
            if l.kind == "R":
                continue
            v = verdict(l, r)
            if v == "SAME FOR BOTH EYES":
                twice_ms += min(l.ms, r.ms)
                twice_draws += r.draws
            print("%4d %4d %7.3f %7.3f %6d  %-30s %s" % (l.seq, r.seq, l.ms, r.ms, l.draws, kind_of(l), v))
        total = left.ms + right.ms
        print("drawn twice with nothing changed: %d draws, %.2f ms of the pair's %.2f ms (%.0f%%); %d records without a partner"
              % (twice_draws, twice_ms, total, 100.0 * twice_ms / total if total else 0.0, unmatched))
        print("(SAME = the vertex and pixel constants of every draw are equal in both frames. A pass that reads a")
        print(" picture which itself differs per eye is still eye-dependent: check its reads with the reads command.)")
    return 0


def cmd_reads(path, args):
    note, frames = load(path)
    fr = pick(frames, args)
    print("%s | frame %d eye %d" % (note, fr.index, fr.eye))
    n = 0
    for r in fr.recs:
        if r.kind != "P":
            continue
        for t in r.reads:
            if t.resolve_seq < 0 and not t.older:
                continue
            n += 1
            if t.resolve_seq >= 0:
                src = fr.by_seq.get(t.resolve_seq)
                if src is None:
                    continue
                maker = next((p for p in reversed(fr.recs[:fr.recs.index(src)]) if p.kind == "P"), None)
                print("pass %d (%s, %d draws) reads %ux%u fmt %u made THIS FRAME by resolve %d (%s of %s)"
                      % (r.seq, kind_of(r), r.draws, t.size[0], t.size[1], t.format, src.seq, src.source,
                         "pass %d, %s" % (maker.seq, kind_of(maker)) if maker else "nothing before it"))
            else:
                print("pass %d (%s, %d draws) reads %ux%u fmt %u made by a resolve of an EARLIER frame"
                      % (r.seq, kind_of(r), r.draws, t.size[0], t.size[1], t.format))
    print("%d reads of resolved pictures" % n)


def totals(fr):
    out = {}
    for r in fr.recs:
        if r.kind != "P":
            continue
        t = out.setdefault(kind_of(r), [0, 0, 0.0])
        t[0] += 1
        t[1] += r.draws
        t[2] += r.ms
    return out


def cmd_compare(a_path, b_path):
    (na, fa), (nb, fb) = load(a_path), load(b_path)
    a = fa[0]
    b = next((f for f in fb if f.eye == a.eye), fb[0])
    print("A: %s frame %d eye %d, %.2f ms\nB: %s frame %d eye %d, %.2f ms" % (na, a.index, a.eye, a.ms, nb, b.index, b.eye, b.ms))
    ta, tb = totals(a), totals(b)
    print("%-32s %6s %6s %8s   %6s %6s %8s   %8s" % ("kind of pass (a guess)", "A n", "draws", "ms", "B n", "draws", "ms", "A-B ms"))
    for k in sorted(set(ta) | set(tb), key=lambda k: -(ta.get(k, [0, 0, 0.0])[2] - tb.get(k, [0, 0, 0.0])[2])):
        x, y = ta.get(k, [0, 0, 0.0]), tb.get(k, [0, 0, 0.0])
        print("%-32s %6d %6d %8.3f   %6d %6d %8.3f   %+8.3f" % (k, x[0], x[1], x[2], y[0], y[1], y[2], x[2] - y[2]))
    print("in order, what only one of them has:")
    n = 0
    for l, r in align(a.recs, b.recs):
        if l is None or r is None:
            one = l or r
            n += 1
            print("  only in %s: seq %d %s, %d draws, %.3f ms" % ("A" if l else "B", one.seq, kind_of(one), one.draws, one.ms))
    print("%d records without a partner" % n)


def cmd_arm(path, args):
    frames = int(args[args.index("--frames") + 1]) if "--frames" in args else 4
    tag = args[args.index("--tag") + 1] if "--tag" in args else ""
    wait = float(args[args.index("--wait") + 1]) if "--wait" in args else ARM_WAIT_S
    out = "%s.%s.tsv" % (path, tag) if tag else path
    if os.path.exists(out):
        os.remove(out)
    with open(path + ".go", "w") as f:
        f.write("%d %d %s" % (frames, 1 if "--draws" in args else 0, tag))
    end = time.time() + wait
    while time.time() < end:
        if os.path.exists(out) and not os.path.exists(path + ".go"):
            time.sleep(ARM_SETTLE_S)
            print(out)
            return 0
        time.sleep(ARM_POLL_S)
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
    if cmd == "eyes":
        return cmd_eyes(argv[2], rest)
    if cmd == "reads":
        return cmd_reads(argv[2], rest)
    if cmd == "compare" and len(argv) > 3:
        return cmd_compare(argv[2], argv[3])
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv) or 0)
