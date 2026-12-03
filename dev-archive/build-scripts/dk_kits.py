"""dk_kits.py -- what does Jackie carry when a level is jumped into? (2026-12-03, DRK-024: looking for a long gun).

    python dk_kits.py <test build folder> <map>[:state] [<map>[:state] ...]

For each map: dk_place.py jumps there (the lowest story state the map has a load set for, or the one given), waits
for play, takes one picture 25 s in, closes the game. Then the run's log is read for the holster readout
(`[HOLSTER] the player's items`: item number, class, flags) and the two-hand class line (`[TWO] in the right hand`).
One line per map goes to dk_kits.tsv beside this script's results. Needs nothing from a person; one game at a time.
"""
import glob, os, re, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
ITEMS = re.compile(r"\[HOLSTER\] the player's items[^:]*: (.*)$")
TWO = re.compile(r"\[TWO\] in the right hand: (.*)$")
OUT = os.path.join(HERE, "dk_kits.tsv")


def last_lines(folder, pattern):
    found = []
    for p in sorted(glob.glob(os.path.join(folder, "logs", "darknessrecomp_*.log")), key=os.path.getmtime):
        with open(p, encoding="utf-8", errors="replace") as f:
            for line in f:
                m = pattern.search(line)
                if m:
                    found.append(m.group(1).strip())
    return found


def main(argv):
    if len(argv) < 2:
        sys.exit(__doc__)
    folder = argv[0]
    prefix = os.path.join(os.environ.get("TEMP", HERE), "dk_kits")
    for spec in argv[1:]:
        name, _, state = spec.partition(":")
        for p in glob.glob(os.path.join(folder, "logs", "darknessrecomp_*.log")):
            os.remove(p)   # this map's log only (a test copy's logs are scratch)
        args = [sys.executable, os.path.join(HERE, "dk_place.py"), folder, name, "rtv", prefix, "--at", "25"]
        if state:
            args += ["--state", state]
        r = subprocess.run(args, capture_output=True, text=True)
        live = "level: live" in r.stdout
        items = last_lines(folder, ITEMS)
        two = last_lines(folder, TWO)
        line = "\t".join([time.strftime("%Y-%m-%d %H:%M"), spec, "live" if live else "NOT LIVE",
                          items[-1] if items else "no readout", " | ".join(two) if two else "-"])
        with open(OUT, "a", encoding="utf-8") as f:
            f.write(line + "\n")
        print(line, flush=True)
        time.sleep(3)


if __name__ == "__main__":
    main(sys.argv[1:])
