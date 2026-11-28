"""dk_anglefind.py -- find where the RUNNING game keeps an angle, from outside, read-only (2026-11-28).

    python dk_anglefind.py snap   <name> <degrees>    look through all of the guest's memory for the angle, in every
                                                      usual form (degrees, radians, turns; also negated and wrapped),
                                                      and keep the places in <name>.json beside the system's temp files
    python dk_anglefind.py narrow <name> <degrees>    after the angle changed: keep only the places that followed it
                                                      in the SAME form
    python dk_anglefind.py show   <name> [n]          the places left, with their value now

Made for the player's view angles (the pitch the right stick moves; then the yaw), so that shots can be made to go
where the gun points. The angle's true value comes from the game's own camera log ([VP] CAMPOS with DK_CAM_LOG=1
and ctl.flat_view=0: pitch = asin of the forward row's third number). Uses dk_memfind.py's reader; never writes.
"""
import json, math, os, sys, tempfile
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_memfind as M

TOL = 0.00002         # as a share of a full turn in each form
CHUNK = 32 * 1024 * 1024
SHOW_DEFAULT = 40     # places printed by "show" when no count is given


def forms(deg):
    """name -> (value, tolerance) for every usual way to store an angle."""
    out = {}
    for sign, sname in ((1.0, ""), (-1.0, "neg ")):
        d = sign * deg
        for wrap, wname in ((0.0, ""), (360.0, " +turn"), (-360.0, " -turn")):
            v = d + wrap
            out[sname + "degrees" + wname] = (v, 360.0 * TOL)
            out[sname + "radians" + wname] = (math.radians(v), 2 * math.pi * TOL)
            out[sname + "turns" + wname] = (v / 360.0, TOL)
    return out


def store(name):
    return os.path.join(tempfile.gettempdir(), "dk_anglefind_%s.json" % name)


def open_game():
    h = M.k32.OpenProcess(M.PROCESS_QUERY_INFORMATION | M.PROCESS_VM_READ, False, M.pid_of(M.EXE))
    if not h:
        sys.exit("could not open the game for reading")
    return h, M.guest_base(h)


def snap(name, deg):
    h, base = open_game()
    want = forms(deg)
    hits = {k: [] for k in want}
    total = 0
    for start, size in M.regions(h, base, base + M.GUEST_SIZE):
        off = 0
        while off < size:
            n = min(CHUNK, size - off)
            data = M.read(h, start + off, n)
            off += n
            if len(data) < 4:
                continue
            total += len(data)
            a = np.frombuffer(data[:len(data) // 4 * 4], dtype=">f4")
            for k, (v, tol) in want.items():
                if abs(v) < tol * 2:
                    continue          # a form whose value is about 0 matches half the memory
                idx = np.nonzero(np.abs(a - v) <= tol)[0]
                if len(idx):
                    g0 = start + off - n - base
                    hits[k].extend(int(g0 + 4 * i) for i in idx[:200000])
    json.dump({"hits": hits, "history": [deg]}, open(store(name), "w"))
    print("read %.0f MB; places per form:" % (total / 1e6), {k: len(v) for k, v in hits.items() if v})


def value_at(h, base, addr):
    d = M.read(h, base + addr, 4)
    return float(np.frombuffer(d, dtype=">f4")[0]) if len(d) == 4 else None


def narrow(name, deg):
    h, base = open_game()
    st = json.load(open(store(name)))
    want = forms(deg)
    for k, addrs in st["hits"].items():
        v, tol = want[k]
        st["hits"][k] = [a for a in addrs if (lambda x: x is not None and abs(x - v) <= tol)(value_at(h, base, a))]
    st["history"].append(deg)
    json.dump(st, open(store(name), "w"))
    print("after", st["history"], "places per form:", {k: len(v) for k, v in st["hits"].items() if v})


def show(name, n=SHOW_DEFAULT):
    h, base = open_game()
    st = json.load(open(store(name)))
    print("angles seen:", st["history"])
    for k, addrs in st["hits"].items():
        for a in addrs[:n]:
            print("%-18s 0x%08X  now %r" % (k, a, value_at(h, base, a)))


if __name__ == "__main__":
    if len(sys.argv) < 3 or sys.argv[1] not in ("snap", "narrow", "show"):
        sys.exit(__doc__)
    if sys.argv[1] == "snap":
        snap(sys.argv[2], float(sys.argv[3]))
    elif sys.argv[1] == "narrow":
        narrow(sys.argv[2], float(sys.argv[3]))
    else:
        show(sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else SHOW_DEFAULT)
