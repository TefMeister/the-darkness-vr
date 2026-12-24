"""dk_grade.py -- which step turns black into grey, green or purple? (F-585, DRK-056, 2026-12-24)

    set DK_BRIDGE_POKE=1, then: python dk_place.py <test copy> <map> rtv <picture prefix> --at 3 --keep
    python dk_grade.py <test copy> <picture prefix>          about 1 min

Opens the journal (a still, mostly black page), reads the game's own colour settings on its engine object (the fields its
xr_pp* / xr_cc_* commands write, sub_825EC690), then turns one thing at a time, takes a picture and says what "black"
came out as: the commonest colour of the page and the share of true black. Everything is put back at the end."""
import glob, os, re, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_own as D
import dk_dc as T
import dk_colour as C
import bridge_client as B
import vb_sim
import numpy as np
from PIL import Image

FIELDS = [("cc_gamma", 0x260, 4), ("cc_blacklevel", 0x270, 4), ("cc_cableprofile/flags", 0x280, 5), ("exposure_exp", 0x2D4, 3),
          ("exposure_scale", 0x2E0, 3), ("contrast", 0x2EC, 1), ("saturation", 0x2F0, 1), ("exposure_blacklevel", 0x2F4, 3), ("levelsmoderate", 0x300, 1)]
SETTLE_S = 1.6


def engine_of(folder):
    logs = sorted(glob.glob(os.path.join(folder, "logs", "darknessrecomp_*.log")), key=os.path.getmtime)
    found = re.findall(r"auto exposure: engine=0x([0-9A-F]{8})", open(logs[-1], encoding="utf-8", errors="replace").read())
    return int(found[-1], 16) if found else 0


def black(prefix, name):
    path = "%s-%s.png" % (prefix, name)
    time.sleep(SETTLE_S)
    vb_sim.screenshot(path, 2.0)
    a = np.asarray(Image.open(path).convert("RGB")).astype(int)
    if a.shape[1] > a.shape[0] * 1.6:
        a = a[:, : a.shape[1] // 2]
    v, n = np.unique(a.reshape(-1, 3), axis=0, return_counts=True)
    top = v[np.argmax(n)]
    print("%-28s commonest colour (%3d %3d %3d)  true black %5.1f %%   %s" % (name, *top, (a.max(axis=2) < 6).mean() * 100, C.measure(path)), flush=True)


def main(folder, prefix):
    eng = engine_of(folder)
    print("engine object 0x%08X" % eng, flush=True)
    with B.Bridge(B.resolve("darknessrecomp.exe")) as b:
        T.frame(); time.sleep(0.5)
        for n, off, count in FIELDS:
            print("  %-22s +0x%03X  %s" % (n, off, b.call("peekf %x %d" % (eng + off, count))), flush=True)
        print("  exposure switch:", b.get("fx.exposure"), b.get("fx.exposure_seen"), flush=True)
        black(prefix, "level")
        T.frame(menu=True); time.sleep(T.TAP_S); T.frame(); time.sleep(T.JOURNAL_S)
        black(prefix, "as-is")
        for name, what in [("exposure-on", [("fx.exposure", "1")]), ("back", [("fx.exposure", "0")])]:
            for k, v in what:
                b.set(k, v)
            black(prefix, name)
        for n, off, count in FIELDS[3:]:
            print("  %-22s in the journal  %s" % (n, b.call("peekf %x %d" % (eng + off, count))), flush=True)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
