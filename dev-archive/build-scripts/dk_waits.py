"""dk_waits.py -- who is waiting, and on whose behalf? The port's busy threads with their callers (DRK-099, 2026-12-31).

    python dk_waits.py <build folder> [--top 6] [--samples 600] [--depth 4] [--lines 8]

dk_threads.py says which function a thread stands in; this also walks up its stack (Windows' own StackWalk64), so a small shared
step (the game's lock, a rest step) is named together with the loop that keeps calling it. Needs the .map files the build puts
beside darknessrecomp.exe and rexgpu-xenos.dll. Each sample holds the thread for a moment: use it for shares, not for rates."""
import argparse
import bisect
import collections
import ctypes
import os
import re
import sys
import time

import dk_threads as T

wt = ctypes.wintypes
MACHINE_AMD64 = 0x8664
CONTEXT_FULL = 0x10000B
ADDR_FLAT = 3
CTX_BYTES = 1232
CTX_FLAGS_AT, CTX_RSP_AT, CTX_RBP_AT, CTX_RIP_AT = 0x30, 0x98, 0xA0, 0xF8
GAP_S = 0.002
DEFAULT_SAMPLES = 600
PROCESS_ALL = T.THREAD_ALL        # the stack reader wants every right on the process; the same bits as for a thread
KDHELP_BYTES = 112                # the tail of Windows' STACKFRAME64, not read here
MAPPED = ("darknessrecomp.exe", "rexgpu-xenos.dll")


class ADDRESS64(ctypes.Structure):
    _fields_ = [("Offset", ctypes.c_ulonglong), ("Segment", wt.WORD), ("Mode", ctypes.c_int)]


class STACKFRAME64(ctypes.Structure):
    _fields_ = [("AddrPC", ADDRESS64), ("AddrReturn", ADDRESS64), ("AddrFrame", ADDRESS64), ("AddrStack", ADDRESS64),
                ("AddrBStore", ADDRESS64), ("FuncTableEntry", ctypes.c_void_p), ("Params", ctypes.c_ulonglong * 4),
                ("Far", wt.BOOL), ("Virtual", wt.BOOL), ("Reserved", ctypes.c_ulonglong * 3), ("KdHelp", ctypes.c_byte * KDHELP_BYTES)]


dbg = ctypes.WinDLL("dbghelp", use_last_error=True)
dbg.SymInitializeW.argtypes = [wt.HANDLE, wt.LPCWSTR, wt.BOOL]
dbg.StackWalk64.argtypes = [wt.DWORD, wt.HANDLE, wt.HANDLE, ctypes.POINTER(STACKFRAME64), ctypes.c_void_p,
                            ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p]


class Names:
    """an address -> "function" for the mapped modules, "[module]" for the others"""
    def __init__(self, folder, mods):
        self.mods, self.maps = mods, {}
        for m in MAPPED:
            path = os.path.join(folder, os.path.splitext(m)[0] + ".map")
            if os.path.isfile(path):
                with open(path, encoding="utf-8", errors="replace") as f:
                    base = int(re.search(r"Preferred load address is ([0-9a-fA-F]+)", f.read(4000)).group(1), 16)
                self.maps[m] = (base,) + T.load_map(path)

    def of(self, rip):
        lo, _, name = next(((lo, hi, n) for lo, hi, n in self.mods if lo <= rip < hi), (0, 0, "?"))
        if name.lower() not in self.maps:
            return "[%s]" % name
        base, addrs, names = self.maps[name.lower()]
        i = bisect.bisect_right(addrs, rip - lo + base) - 1
        return re.sub(r"^\?*(__imp__)?", "", names[i]).split("@@")[0][:60] if i >= 0 else "?"


def walk(hp, h, depth):
    ctx = (ctypes.c_byte * (CTX_BYTES + 16))()
    at = (ctypes.addressof(ctx) + 15) & ~15
    ctypes.c_uint32.from_address(at + CTX_FLAGS_AT).value = CONTEXT_FULL
    if T.k32.SuspendThread(h) == T.SUSPEND_FAILED:
        return []
    try:
        if not T.k32.GetThreadContext(h, ctypes.cast(at, ctypes.POINTER(T.CONTEXT))):
            return []
        fr = STACKFRAME64()
        for part, off in ((fr.AddrPC, CTX_RIP_AT), (fr.AddrFrame, CTX_RBP_AT), (fr.AddrStack, CTX_RSP_AT)):
            part.Offset, part.Mode = ctypes.c_uint64.from_address(at + off).value, ADDR_FLAT
        out = []
        while len(out) < depth and dbg.StackWalk64(MACHINE_AMD64, hp, h, ctypes.byref(fr), at, None,
                                                   dbg.SymFunctionTableAccess64, dbg.SymGetModuleBase64, None):
            if not fr.AddrPC.Offset:
                break
            out.append(fr.AddrPC.Offset)
        return out
    finally:
        T.k32.ResumeThread(h)


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("folder")
    p.add_argument("--top", type=int, default=6)
    p.add_argument("--samples", type=int, default=DEFAULT_SAMPLES)
    p.add_argument("--depth", type=int, default=4)
    p.add_argument("--lines", type=int, default=8)
    a = p.parse_args()
    pid, tids = T.pid_and_threads()
    names = Names(a.folder, T.modules(pid))
    hp = T.k32.OpenProcess(PROCESS_ALL, False, pid)
    if not dbg.SymInitializeW(hp, None, True):
        sys.exit("Windows' stack reader did not start (%d)" % ctypes.get_last_error())
    hs = {t: h for t, h in ((t, T.k32.OpenThread(T.THREAD_ALL, False, t)) for t in tids) if h}
    before = {t: T.cpu_ms(h) for t, h in hs.items()}
    time.sleep(T.BUSY_WINDOW_S)
    load = {t: (T.cpu_ms(h) - before[t]) / (T.BUSY_WINDOW_S * T.MS_PER_S / T.PERCENT) for t, h in hs.items()}
    print("%d threads, together %.0f %% of a core" % (len(hs), sum(load.values())))
    busiest = sorted(load, key=load.get, reverse=True)[:a.top]
    got = {t: [] for t in busiest}
    for _ in range(a.samples):               # every thread once a round: all of them in the time of one
        for t in busiest:
            c = walk(hp, hs[t], a.depth)
            if c:
                got[t].append(c)
        time.sleep(GAP_S)
    for t in busiest:
        chains, leaves, n = collections.Counter(), collections.Counter(), len(got[t])
        for c in got[t]:
            said = [names.of(x) for x in c]
            leaves[said[0]] += 1
            chains[" < ".join(s for i, s in enumerate(said) if i == 0 or s != said[i - 1])] += 1
        print("\nthread %d: %.0f %% of a core, %d samples" % (t, load[t], n))
        print("   standing in: " + ", ".join("%s %.0f %%" % (k, 100 * v / max(n, 1)) for k, v in leaves.most_common(a.lines)))
        for k, v in chains.most_common(a.lines):
            print("   %5.1f %%  %s" % (100 * v / max(n, 1), k))


if __name__ == "__main__":
    main()
