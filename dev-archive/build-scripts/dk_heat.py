"""dk_heat.py -- how hot does the game make the processor, and what does a live switch do to it? (DRK-099, 2026-12-31)

    python dk_heat.py                                       just watch for 20 s: heat, power, clock, pairs a second
    python dk_heat.py --rounds 3 "as is: wait.mode=0" "rest: wait.mode=2"      the ways taking turns, forwards and back
    python dk_heat.py --idle                                no game: the same numbers for the PC at rest

A level on the pretend headset, the game standing still. The numbers come from LibreHardwareMonitor's own web page on this PC
(its "Remote Web Server", port 8085), once a second. Each way gets SETTLE_S to warm up or cool down before its window counts.
Two ways, two rounds = about a minute; --window and --rounds for a longer look.
Watts are the steadiest number: they follow a change at once, the degrees trail it and are cut off at the chip's own limit (100)."""
import argparse
import json
import statistics
import time
import urllib.request

SENSORS_URL = "http://localhost:8085/data.json"
SETTLE_S = 5.0
STEP_S = 1.0
WATCH_S = 20.0                     # just watching, no switches: at least this long
HOT_C = 95.0
PACKAGE_W, CORES_W = "/intelcpu/0/power/0", "/intelcpu/0/power/1"
HOTTEST_C, AVERAGE_C, LOAD = "/intelcpu/0/temperature/0", "/intelcpu/0/temperature/1", "/intelcpu/0/load/0"
P_CLOCKS = tuple("/intelcpu/0/clock/%d" % n for n in range(1, 7))
RATE_VAR = "fingers.frames"       # the hands are worked out once per eye
EYES = 2


def sensors():
    with urllib.request.urlopen(SENSORS_URL, timeout=5) as r:
        tree = json.loads(r.read().decode("utf-8", "replace"))
    out, todo = {}, [tree]
    while todo:
        n = todo.pop()
        todo.extend(n.get("Children", ()))
        if n.get("SensorId") and n.get("Value"):
            try:
                out[n["SensorId"]] = float(n["Value"].split()[0].replace(",", "."))
            except ValueError:
                pass
    return out


def window(secs, game):
    """one window: (watts, hottest core mean, share of it at HOT_C or more, highest, clock, load, pairs a second)"""
    rows = []
    n0, t0 = (game.num(RATE_VAR) if game else 0.0), time.perf_counter()
    while time.perf_counter() - t0 < secs:
        rows.append(sensors())
        time.sleep(STEP_S)
    n1, t1 = (game.num(RATE_VAR) if game else 0.0), time.perf_counter()
    hot = [r[HOTTEST_C] for r in rows]
    return {"watts": statistics.mean(r[PACKAGE_W] for r in rows), "hottest": statistics.mean(hot),
            "at_limit": 100.0 * sum(h >= HOT_C for h in hot) / len(hot), "highest": max(hot),
            "mhz": statistics.mean(statistics.mean(r[c] for c in P_CLOCKS) for r in rows),
            "load": statistics.mean(r[LOAD] for r in rows), "rate": (n1 - n0) / EYES / (t1 - t0)}


def show(name, w):
    print("%-16s %5.1f W | hottest core %5.1f C (highest %3.0f, %3.0f %% of the time at %d or more) | P-cores %4.0f MHz | all cores %4.1f %% busy | %5.1f pairs a second"
          % (name, w["watts"], w["hottest"], w["highest"], w["at_limit"], HOT_C, w["mhz"], w["load"], w["rate"]), flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--rounds", type=int, default=2)
    p.add_argument("--window", type=float, default=8.0)
    p.add_argument("--settle", type=float, default=SETTLE_S, help="seconds each way gets before its window counts (the cores.* switches need 20: threads are sorted over 10 s)")
    p.add_argument("--idle", action="store_true", help="no game running")
    p.add_argument("ways", nargs="*")
    a = p.parse_args()
    if a.idle:
        show("the PC at rest", window(a.window, None))
        return
    import dk_kick as K
    if not a.ways:
        show("as it is", window(max(a.window, WATCH_S), K))
        return
    ways = [(w.split(":", 1)[0], [s.split("=") for s in w.split(":", 1)[1].split()]) for w in a.ways]
    first = {k: K.vals(k)[k] for k in {k for _, sets in ways for k, _ in sets}}
    got = {n: [] for n, _ in ways}

    def use(sets):
        for k, v in {**first, **{k: v for k, v in sets}}.items():
            K.say(k, v)
    try:
        for n in range(a.rounds):
            for name, sets in (ways if n % 2 == 0 else ways[::-1]):
                use(sets)
                time.sleep(a.settle)
                got[name].append(window(a.window, K))
                show(name, got[name][-1])
    finally:
        use([])
    print("--- the middle of %d rounds" % a.rounds)
    for name, _ in ways:
        show(name, {k: statistics.median(w[k] for w in got[name]) for k in got[name][0]})


if __name__ == "__main__":
    main()
