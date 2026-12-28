"""dk_callers.py -- who in the drawing library calls the copying and the Windows work? (DRK-073, 2026-12-28)

    python dk_callers.py <rexgpu-xenos.map> [--samples 2500] [--names 14]

Finds the busy thread that spends its time in rexgpu-xenos.dll, holds it for a moment per sample, and when it stands in another
module (VCRUNTIME140 = memory copies, ntdll = locks, memory, waiting; the graphics driver; Direct3D) reads the top of its stack for the
first address inside the drawing library: the function that asked for the work. A stale address can stand there, so small shares mean nothing."""
import argparse
import bisect
import collections
import ctypes
import re
import time

import dk_threads as T

STACK_QWORDS = 96
GAP_S = 0.001
LIB = "rexgpu-xenos.dll"
TOP_THREADS = 4


def main():
    p = argparse.ArgumentParser()
    p.add_argument("map")
    p.add_argument("--samples", type=int, default=2500)
    p.add_argument("--names", type=int, default=14)
    a = p.parse_args()
    with open(a.map, encoding="utf-8", errors="replace") as f:
        base = int(re.search(r"Preferred load address is ([0-9a-fA-F]+)", f.read(4000)).group(1), 16)
    addrs, names = T.load_map(a.map)
    pid, tids = T.pid_and_threads()
    mods = T.modules(pid)
    lib = next((lo, hi) for lo, hi, n in mods if n.lower() == LIB)
    hp = T.k32.OpenProcess(T.PROCESS_QUERY_READ, False, pid)
    T.k32.ReadProcessMemory.argtypes = [T.wt.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p]
    hs = {t: T.k32.OpenThread(T.THREAD_ALL, False, t) for t in tids}
    hs = {t: h for t, h in hs.items() if h}
    before = {t: T.cpu_ms(h) for t, h in hs.items()}
    time.sleep(1.5)
    busy = sorted(((T.cpu_ms(h) - before[t], t) for t, h in hs.items()), reverse=True)[:TOP_THREADS]
    ctx, stack = T.CONTEXT(), (ctypes.c_ulonglong * STACK_QWORDS)()

    def held(h):
        ctx.ContextFlags = T.CONTEXT_CONTROL
        if T.k32.SuspendThread(h) == T.SUSPEND_FAILED:
            return None
        ok = T.k32.GetThreadContext(h, ctypes.byref(ctx))
        inside = lib[0] <= ctx.Rip < lib[1]
        if ok and not inside:
            ctypes.memset(stack, 0, ctypes.sizeof(stack))
            T.k32.ReadProcessMemory(hp, ctx.Rsp, stack, ctypes.sizeof(stack), None)
        T.k32.ResumeThread(h)
        return ctx.Rip if ok else None

    def func(at):
        i = bisect.bisect_right(addrs, at - lib[0] + base) - 1
        return names[i] if i >= 0 else "?"

    def module(at):
        return next((n for lo, hi, n in mods if lo <= at < hi), "(none)")

    def in_lib(t):                 # spread over a second: back-to-back looks all see the same moment
        hits = 0
        for _ in range(150):
            hits += lib[0] <= (held(hs[t]) or 0) < lib[1]
            time.sleep(0.002)
        return hits
    drawing = max((t for _, t in busy), key=in_lib)
    who, total = collections.defaultdict(collections.Counter), 0
    for _ in range(a.samples):
        rip = held(hs[drawing])
        time.sleep(GAP_S)
        if rip is None:
            continue
        total += 1
        caller = rip if lib[0] <= rip < lib[1] else next((x for x in stack if lib[0] <= x < lib[1]), 0)
        who[module(rip)][func(caller) if caller else "(not found)"] += 1
    for m, c in sorted(who.items(), key=lambda x: -sum(x[1].values())):
        share = 100 * sum(c.values()) / total
        if share < 1.5:
            continue
        print("%-22s %5.1f %%" % (m, share))
        for n, k in c.most_common(a.names):
            if 100 * k / total >= 0.4:
                print("      %5.1f %%  %s" % (100 * k / total, n[:100]))


if __name__ == "__main__":
    main()
