"""dk_slide_trace.py -- where a gun's slide is DRAWN on every frame of a shot: the game's own animation plus what the port
adds (2026-12-28, DRK-039 / DRK-093; the reader's find: on the 1911 and the .50 the two made a double stroke).

    python dk_slide_trace.py <build folder> [g15 g4 ...] [shots 6]

Fires single shots on the pretend headset and reads kick.frame, kick.game_slide and gunmodel.rack_off as fast as the bridge
answers; the readings of all shots are laid over each other by frame. Prints game / added / drawn a frame and counts the
humps of the drawn line (a rise of more than HUMP after a fall of more than HUMP is a new one): 1 = one clean stroke.
PASS / FAIL a gun, FAILS=n at the end. The game must be in a level with VR Bench on (dk_place.py ... --keep). "ahead" should be under one frame: more = the gun's
lead in vr_gun_table.cpp is off.
"""
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_kick as K  # noqa: E402
import dk_moves as M  # noqa: E402
import dk_moves_all as A  # noqa: E402
import dk_shoot as G  # noqa: E402

HUMP = 0.25          # world units (about 6 mm)
LAST = 26


# two recorded lines (game + added, frame by frame), the check on the check: b123's .50 is the fault, b124's is one wobbly reading
B123_50 = [1.60, 1.60, 1.14, 0.64, 0.79, 1.29, 1.77, 2.07, 2.26, 2.25, 2.12, 1.83, 1.85, 1.18, 1.28, 1.34, 0.95, 0.31, 0.55]
B124_50 = [0.04, 0.04, 0.23, 0.08, 0.86, 0.42, 1.39, 2.08, 2.03, 1.86, 2.25, 2.06, 2.02, 1.73, 1.63, 1.01, 0.61, 0.14, 0.08, 0.0]


def smooth(line):
    """the middle one of three neighbours: kick.frame and the slide are read a moment apart, one reading can be a frame off"""
    return [sorted(line[max(0, i - 1):i + 2])[len(line[max(0, i - 1):i + 2]) // 2] for i in range(len(line))]


def humps(line):
    line = smooth(line)
    n, low, high, up = 0, 0.0, 0.0, False
    for v in line:
        if up:
            high = max(high, v)
            if v < high - HUMP:
                up, low = False, v
        else:
            low = min(low, v)
            if v > low + HUMP:
                up, high, n = True, v, n + 1
    return n


def ahead(t, tries=tuple(i * 0.25 for i in range(-8, 41))):
    """(frames, average miss): how far the game's own slide is ahead of the curve the port holds a frame on"""
    fs = sorted(t)

    def curve(f):
        for a, b in zip(fs, fs[1:]):
            if a <= f <= b:
                return t[a][2] + (t[b][2] - t[a][2]) * (f - a) / (b - a)
        return 0.0
    return min(((x, sum(abs(t[f][0] - curve(f + x)) for f in fs) / max(1, len(fs))) for x in tries), key=lambda p: (p[1], abs(p[0])))


def trace(shots, what):
    seen = {}
    for i in range(shots):
        if what == "g0" and K.num("reload.rounds") < 3:
            break
        if i % 2 == 0 and what != "g0":
            if not K.refill(what):
                sys.exit("no fresh %s: nothing judged" % what)
        K.tap()
        end = time.time() + max(0.75, K.num("kick.frames") / 60.0 + 0.1)
        while time.time() < end:
            v = {k: float(x) for k, x in K.vals("kick.in_shot", "kick.frame", "kick.game_slide", "gunmodel.rack_off", "kick.slide_back").items()}
            if v["kick.in_shot"]:
                seen.setdefault(int(round(v["kick.frame"])), []).append((v["kick.game_slide"], v["gunmodel.rack_off"], v["kick.slide_back"]))
    return {f: tuple(sorted(x[i] for x in r)[len(r) // 2] for i in (0, 1, 2)) for f, r in seen.items()}


def main(argv):
    if not argv:
        sys.exit(__doc__)
    if (humps(B123_50), humps(B124_50)) != (2, 1):
        sys.exit("the check itself is broken: the two recorded lines give %d and %d strokes, not 2 and 1" % (humps(B123_50), humps(B124_50)))
    if not K.in_level():
        sys.exit("no level on the headset yet: nothing run")
    shots = int(argv[argv.index("shots") + 1]) if "shots" in argv else 6
    G.hold(0.0, 0.0, 0.0)
    for what in [a for a in argv[1:] if re.fullmatch(r"g\d+", a)] or ["g15"]:
        K.hang_up()
        want = 0 if what == "g0" else A.IS_TABLE.get(int(what[1:]))     # g0 = the 1911 he starts with: never given, so never refilled
        if want is not None and not A.take_right_one(want):
            A.T.bring(what)
            A.take_right_one(want)
        time.sleep(1.5)
        t = trace(shots, what)
        name = str(K.vals("gunmodel.gun_text")["gunmodel.gun_text"]).split(":")[0]
        print("%s %s" % (what, name))
        lead, off = ahead(t)
        line = [(f, *t[f][:2]) for f in sorted(t) if f <= LAST]
        print("   frame " + " ".join("%5d" % f for f, _, _ in line))
        print("   game  " + " ".join("%5.2f" % g for _, g, _ in line))
        print("   added " + " ".join("%5.2f" % a for _, _, a in line))
        print("   the flash is %+.1f frames from the kick" % K.num("kick.flash_lead"))
        print("   the game's slide runs %.1f frames ahead of its curve at the port's own frame (%.2f units off on the average there, %.2f with no lead)" % (lead, off, ahead(t, (0.0,))[1]))
        n = humps([g + a for _, g, a in line])
        M.check(n <= 1 and len(line) > 8, "%s: %d stroke(s) a shot, %d frames read, furthest %.2f" % (name, n, len(line), max([g + a for _, g, a in line] or [0])))
    G.main(["pass"])
    print("FAILS=%d" % M.g_fail)
    return M.g_fail


if __name__ == "__main__":
    sys.exit(1 if main(sys.argv[1:]) else 0)
