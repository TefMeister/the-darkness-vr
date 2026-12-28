"""dk_priority.py -- does the frame rate rise when the drawing thread goes first? (DRK-073, idea 1, 2026-12-28)

    python dk_priority.py [--build C:/NonSteam/the-darkness/build-test-bNNN] [--rounds 4] [--window 9]

A level on the pretend headset, the game standing still; nothing is built or installed. In turns, forwards and back so that a slow
change of the scene falls on all alike:
  normal   as the game starts
  high     the whole game's priority High
  thread   the game normal, its busiest thread (the drawing one) at the highest thread priority
  fast     as `thread`, and that thread only on the processor's fast cores (asked of Windows, not assumed)
Eye pairs a second come from the port's own count (fingers.frames, two a pair). Everything is put back at the end."""
import argparse
import ctypes
import ctypes.wintypes as wt
import glob
import os
import statistics
import struct
import time

import dk_kick as K
import dk_threads as T

k32 = ctypes.WinDLL("kernel32", use_last_error=True)
k32.OpenProcess.restype = wt.HANDLE
k32.OpenThread.restype = wt.HANDLE
k32.SetPriorityClass.argtypes = [wt.HANDLE, wt.DWORD]
k32.SetThreadPriority.argtypes = [wt.HANDLE, ctypes.c_int]
k32.GetThreadPriority.argtypes = [wt.HANDLE]
k32.SetThreadSelectedCpuSets.argtypes = [wt.HANDLE, ctypes.c_void_p, wt.ULONG]
SET_INFORMATION, NORMAL_CLASS, HIGH_CLASS, HIGHEST = 0x0200, 0x20, 0x80, 2
BUSY_S, SETTLE_S = 3.0, 1.5
MODES = ("normal", "high", "thread", "fast")


def fast_sets():
    """The CPU set ids of the most capable cores (SYSTEM_CPU_SET_INFORMATION: id at +8, efficiency class at +18)."""
    need = wt.ULONG(0)
    k32.GetSystemCpuSetInformation(None, 0, ctypes.byref(need), None, 0)
    buf = ctypes.create_string_buffer(need.value)
    if not k32.GetSystemCpuSetInformation(buf, need, ctypes.byref(need), None, 0):
        return []
    rows, at = [], 0
    while at < need.value:
        size, _kind, ident = struct.unpack_from("<III", buf, at)
        rows.append((buf.raw[at + 18], ident))
        at += size
    best = max(r[0] for r in rows)
    return [i for c, i in rows if c == best] if min(r[0] for r in rows) != best else []


def busiest(tids):
    hs = {t: k32.OpenThread(T.THREAD_ALL, False, t) for t in tids}
    a = {t: T.cpu_ms(h) for t, h in hs.items() if h}
    time.sleep(BUSY_S)
    b = {t: T.cpu_ms(hs[t]) - a[t] for t in a}
    t = max(b, key=b.get)
    return t, hs[t], b[t] / (BUSY_S * 1000)


def pairs():
    """The eye pairs drawn so far: the hands are worked out once per eye (fingers.frames)."""
    return K.num("fingers.frames") / 2, time.perf_counter()


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--build", default="")
    p.add_argument("--rounds", type=int, default=4)
    p.add_argument("--window", type=float, default=9.0)
    a = p.parse_args()
    build = a.build or max(glob.glob("C:/NonSteam/the-darkness/build-test-*"), key=os.path.getmtime)
    pid, tids = T.pid_and_threads()
    game = k32.OpenProcess(SET_INFORMATION, False, pid)
    tid, th, share = busiest(tids)
    sets = fast_sets()
    ids = (wt.ULONG * len(sets))(*sets)
    print("%s; busiest thread %d at %.0f %% of a core, priority %d; %d fast lanes" % (os.path.basename(build), tid, 100 * share, k32.GetThreadPriority(th), len(sets)))

    def mode(m):
        ok = k32.SetPriorityClass(game, HIGH_CLASS if m == "high" else NORMAL_CLASS)
        ok = k32.SetThreadPriority(th, HIGHEST if m in ("thread", "fast") else 0) and ok
        on = m == "fast" and sets
        ok = k32.SetThreadSelectedCpuSets(th, ids if on else None, len(sets) if on else 0) and ok
        if not ok:
            print("  %s was refused (%d)" % (m, ctypes.get_last_error()))

    got = {m: [] for m in MODES}
    try:
        for n in range(a.rounds):
            for m in (MODES if n % 2 == 0 else MODES[::-1]):
                mode(m)
                time.sleep(SETTLE_S)
                n0, t0 = pairs()
                time.sleep(a.window)
                n1, t1 = pairs()
                got[m].append((n1 - n0) / (t1 - t0))
    finally:
        mode("normal")
    base = None
    for m in MODES:
        r = got[m]
        mid = statistics.median(r) if r else 0
        base = base or mid
        print("%-7s %s  middle %.1f pairs a second (%+.0f %%)" % (m, " ".join("%5.1f" % x for x in r), mid, 100 * (mid / base - 1) if base else 0))


if __name__ == "__main__":
    main()
