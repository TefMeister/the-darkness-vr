"""dk_try.py -- one unattended frame-rate try of a TEST copy of the VR build on the pretend headset (2026-11-10).

Sets the given settings in the test folder's darknessrecomp.toml (keys given as key=value; "key=" removes the key),
switches VR Bench on for that exe, drives to the alley (dk_sim_drive.py), measures the game's frames a second from the
game's own log over the idle time and the graphics card's load, closes the game by its window, and appends one line
to the results table.

  python dk_try.py <test build folder> <label> [key=value ...] [--idle 45] [--env NAME=VALUE ...] [--walk]

--walk (2026-11-28): after the idle measurement the pretend sticks walk forward, turn right and walk back, and the
game's own camera log ([VP] CAMPOS; the run sets DK_CAM_LOG=1) gives the walking speed, the turning speed, how long
the game took to answer the stick and how even the movement was. Made to compare the eyes' freeze on and off.

Refuses a folder whose name has no "test" in it, so the installed build's settings are never touched.
"""
import argparse, atexit, ctypes, ctypes.wintypes as wt, datetime as dt, glob, os, re, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
VRBENCH = os.path.expanduser("~/github-backups/_lanes-next-wt/plugins/lanes/tools/vrbench/vrbench.py")
RESULTS = "D:/the-darkness-build/gputrace/tries.tsv"
SETTLE_S = 12.0          # after the last press, before counting
IDLE_DEFAULT_S = 45.0    # how long to sit in the level and measure
CLOSE_POLLS = 20         # half-second looks for the game to be gone after the close message
WM_CLOSE = 0x0010
FRAME_LINE = re.compile(r"^\[(.{23})\].*\[VP\] FREEZE frames=(\d+)")
PAIR_LINE = re.compile(r"^\[(.{23})\].*\[XR\] frames=(\d+)")


_KEPT = {}


def _bench_off():
    """2026-11-28: the run switched VR Bench on and never off, so Tefa's next real headset start had no controls."""
    subprocess.run([sys.executable, VRBENCH, "stop"], capture_output=True, text=True)


def arm():
    """Called by the script that switches VR Bench ON. 2026-12-27: this used to be registered when the module was
    imported, so any helper that only borrowed take_shot() switched the pretend controllers off as it ended, under a
    game kept running (dk_place.py --keep): the kept game then took no sticks and no presses."""
    atexit.register(_bench_off)


def _put_back():
    for path, text in _KEPT.items():
        open(path, "w", encoding="utf-8", newline="\n").write(text)


def set_toml(path, pairs):
    """Set the keys for this run only: the file is put back as it was when the script ends (2026-11-28: a picture
    run left a test copy on "rov", ports b033 and b034 were made from that copy and shipped the slow method)."""
    if not pairs:
        return
    if path not in _KEPT:
        if not _KEPT:
            atexit.register(_put_back)
        _KEPT[path] = open(path, encoding="utf-8").read()
    lines = open(path, encoding="utf-8").read().splitlines()
    for key, value in pairs:
        lines = [l for l in lines if not re.match(r"\s*%s\s*=" % re.escape(key), l)]
        if value != "":
            lines.append("%s = %s" % (key, value))
    open(path, "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")


def line_reading(line, pattern, since):
    """(time, counter) from one log line, or None."""
    m = pattern.search(line)
    if not m:
        return None
    t = dt.datetime.strptime(m.group(1), "%Y-%m-%d %H:%M:%S.%f")
    return (t, int(m.group(2))) if t >= since else None


def readings(folder, pattern, since):
    out = []
    logs = [p for p in glob.glob(os.path.join(folder, "logs", "darknessrecomp_*.log"))
            if os.path.getmtime(p) >= since.timestamp()]
    for p in logs:
        with open(p, encoding="utf-8", errors="replace") as f:
            out.extend(r for r in (line_reading(line, pattern, since) for line in f) if r)
    return sorted(out)


def rate(v):
    if len(v) < 2 or (v[-1][0] - v[0][0]).total_seconds() < 5:
        return None
    return (v[-1][1] - v[0][1]) / (v[-1][0] - v[0][0]).total_seconds()


def card_load(seconds):
    vals = []
    end = time.time() + seconds
    while time.time() < end:
        r = subprocess.run(["nvidia-smi", "--query-gpu=utilization.gpu", "--format=csv,noheader,nounits"],
                           capture_output=True, text=True)
        try:
            vals.append(int(r.stdout.strip().splitlines()[0]))
        except (ValueError, IndexError):
            pass
        time.sleep(1.0)
    return sum(vals) / len(vals) if vals else None


def close_game():
    user32 = ctypes.windll.user32
    found = []

    def each(hwnd, _):
        pid = wt.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
        if pid.value in pids and user32.IsWindowVisible(hwnd):
            found.append(hwnd)
        return True

    r = subprocess.run(["tasklist", "/FI", "IMAGENAME eq darknessrecomp.exe", "/FO", "CSV", "/NH"],
                       capture_output=True, text=True)
    pids = {int(l.split('","')[1]) for l in r.stdout.splitlines() if l.startswith('"darknessrecomp')}
    user32.EnumWindows(ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)(each), 0)
    for h in found:
        user32.PostMessageW(h, WM_CLOSE, 0, 0)
    for _ in range(CLOSE_POLLS):
        time.sleep(0.5)
        r = subprocess.run(["tasklist", "/FI", "IMAGENAME eq darknessrecomp.exe", "/NH"], capture_output=True, text=True)
        if "darknessrecomp" not in r.stdout:
            return True
    return False


def take_shot(path):
    sys.path.insert(0, HERE)
    import winshot
    from PIL import Image
    r = subprocess.run(["tasklist", "/FI", "IMAGENAME eq darknessrecomp.exe", "/FO", "CSV", "/NH"],
                       capture_output=True, text=True)
    pid = int(r.stdout.splitlines()[0].split('","')[1])
    hwnd = winshot.find_window(pid)
    Image.fromarray(winshot.grab(hwnd)).save(path)


CAM_LINE = re.compile(r"^\[(.{23})\].*\[VP\] CAMPOS ms=(\d+) out=(0x[0-9A-F]+) pos=\(([-\d.]+) ([-\d.]+) ([-\d.]+)\) "
                      r"fwd=\(([-\d.]+) ([-\d.]+) ([-\d.]+)\)")
# Forward and back come before the turn, so both walk the same stretch in every run (after a turn the way back ran
# into a wall in some runs and the speeds could not be compared).
WALK_PLAN = (("rest", None, None, 2.0), ("forward", "left", (0.0, 1.0), 3.0), ("rest", None, None, 1.5),
             ("back", "left", (0.0, -1.0), 3.0), ("rest", None, None, 1.5),
             ("turn right", "right", (1.0, 0.0), 3.0), ("rest", None, None, 1.5))


def walk_sticks():
    """The pretend sticks, by WALK_PLAN. Returns [(name, start, end)] in this PC's time."""
    sys.path.insert(0, os.path.dirname(VRBENCH))
    import vb_input as I, vb_settings as S
    hands = {"left": S.HAND_LEFT, "right": S.HAND_RIGHT}
    out = []
    for name, hand, stick, seconds in WALK_PLAN:
        t0 = dt.datetime.now()
        if hand:
            I.write(I.Input().mode(poses="pass", buttons="set").hand(hands[hand], stick=stick))
        time.sleep(seconds)
        if hand:
            I.write(I.Input().mode(poses="pass", buttons="set").hand(hands[hand], stick=(0.0, 0.0)))
        out.append((name, t0, dt.datetime.now()))
    return out


def middle(v, q):
    v = sorted(v)
    return v[min(len(v) - 1, int(q * len(v)))] if v else None


def walk_report(folder, phases):
    """Speeds from the camera log. One line of text per moving phase."""
    import math
    since = phases[0][1]
    rows = {}
    for path in glob.glob(os.path.join(folder, "logs", "darknessrecomp_*.log")):
        if os.path.getmtime(path) < since.timestamp():
            continue
        with open(path, encoding="utf-8", errors="replace") as f:
            for line in f:
                m = CAM_LINE.search(line)
                if m:
                    t = dt.datetime.strptime(m.group(1), "%Y-%m-%d %H:%M:%S.%f")
                    rows.setdefault(m.group(3), []).append((t, int(m.group(2))) + tuple(float(x) for x in m.groups()[3:]))
    if not rows:
        return ["no [VP] CAMPOS lines (DK_CAM_LOG=1 not seen by the game?)"]
    cam = sorted(max(rows.values(), key=len))
    out = []
    for name, t0, t1 in phases:
        if name == "rest":
            continue
        pts = [r for r in cam if t0 <= r[0] <= t1 + dt.timedelta(seconds=0.5)]
        if len(pts) < 5:
            out.append("%s: only %d camera readings" % (name, len(pts)))
            continue
        steps = []
        for a, b in zip(pts, pts[1:]):
            secs = (b[1] - a[1]) / 1000.0
            if secs <= 0:
                continue
            dist = math.dist(a[2:5], b[2:5])
            dot = max(-1.0, min(1.0, sum(x * y for x, y in zip(a[5:8], b[5:8]))))
            steps.append(((b[0] - t0).total_seconds(), dist / secs, math.degrees(math.acos(dot)) / secs))
        k = 2 if name.startswith("turn") else 1
        vals = [st[k] for st in steps]
        top = middle(vals, 0.5) or 0.0
        moving = [st for st in steps if st[k] > 0.2 * top] if top > 0 else []
        answered = moving[0][0] if moving else None
        # the middle of the hold only: from 1 s after the stick went over to its release
        mid = [st[k] for st in steps if 1.0 <= st[0] <= (t1 - t0).total_seconds()]
        total = math.dist(pts[0][2:5], pts[-1][2:5])
        unit = "degrees/s" if k == 2 else "units/s"
        out.append("%s: middle %.1f %s (slowest tenth %.1f, fastest tenth %.1f, fastest %.1f), answered after %s s, "
                   "moved %.1f units in all, %d readings"
                   % (name, middle(mid, 0.5) or 0.0, unit, middle(mid, 0.1) or 0.0, middle(mid, 0.9) or 0.0,
                      max(mid) if mid else 0.0, "none" if answered is None else "%.2f" % answered, total, len(pts)))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("folder")
    ap.add_argument("label")
    ap.add_argument("settings", nargs="*")
    ap.add_argument("--idle", type=float, default=IDLE_DEFAULT_S)
    ap.add_argument("--env", action="append", default=[])
    ap.add_argument("--shot", default="", help="save a picture of the game's window here before closing (outside every repo)")
    ap.add_argument("--walk", action="store_true", help="walk and turn with the pretend sticks and report the speeds")
    a = ap.parse_args()
    if a.walk and not any(e.startswith("DK_CAM_LOG=") for e in a.env):
        a.env.append("DK_CAM_LOG=1")
    if "test" not in os.path.basename(os.path.normpath(a.folder)).lower():
        sys.exit("refused: the folder name has no 'test' in it")
    pairs = [s.split("=", 1) for s in a.settings]
    set_toml(os.path.join(a.folder, "darknessrecomp.toml"), pairs)
    env = dict(os.environ)
    for e in a.env:
        k, v = e.split("=", 1)
        env[k] = v
    import dk_clash; dk_clash.take_or_exit()   # 2026-11-14: one game at a time on this PC
    env[dk_clash.TAKEN_ENV] = "1"
    exe = os.path.join(a.folder, "darknessrecomp.exe")
    arm()
    subprocess.run([sys.executable, VRBENCH, "start", exe], capture_output=True, text=True)
    drive = subprocess.Popen([sys.executable, os.path.join(HERE, "dk_sim_drive.py"), a.folder, str(a.idle)],
                             stdout=subprocess.PIPE, text=True, env=env)
    idle_from = None
    for line in drive.stdout:
        if "now idling" in line:
            idle_from = dt.datetime.now() + dt.timedelta(seconds=SETTLE_S)
            break
    if idle_from is None:
        sys.exit("the drive script ended before the level")
    time.sleep(SETTLE_S)
    load = card_load(max(5.0, a.idle - SETTLE_S - 3.0))
    drive.wait()
    frames = rate(readings(a.folder, FRAME_LINE, idle_from))
    pairs_s = rate(readings(a.folder, PAIR_LINE, idle_from))
    walked = walk_report(a.folder, walk_sticks()) if a.walk else []
    if a.shot:
        take_shot(a.shot)
    closed = close_game()
    if closed:
        dk_clash.release()   # 2026-11-14: give the one-game lock back
    fmt = lambda x: "none" if x is None else "%.1f" % x
    line = "\t".join([dt.datetime.now().strftime("%Y-%m-%d %H:%M"), a.label, " ".join(a.settings + a.env) or "-",
                      fmt(frames), fmt(pairs_s), fmt(load), "closed" if closed else "STILL RUNNING"])
    os.makedirs(os.path.dirname(RESULTS), exist_ok=True)
    with open(RESULTS, "a", encoding="utf-8") as f:
        f.write(line + "\n")
    print("when\tlabel\tsettings\tgame frames/s\teye pairs/s\tcard %\tgame")
    print(line)
    for w in walked:
        print("WALK " + a.label + " | " + w)
    if walked:
        with open(RESULTS.replace("tries.tsv", "walks.txt"), "a", encoding="utf-8") as f:
            f.write("".join("%s\t%s\t%s\n" % (dt.datetime.now().strftime("%Y-%m-%d %H:%M"), a.label, w) for w in walked))


if __name__ == "__main__":
    main()
