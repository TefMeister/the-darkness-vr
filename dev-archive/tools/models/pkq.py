"""pkq.py <regex>: the files whose name fits, their size, in how many levels, and in which when there are few."""
import json
import re
import sys

import where

ALWAYS = ("GUIPrecache", "GameContext_Create")


def level(pack):
    return pack.split("_0")[0].replace("_Common", "").replace("_Precache", "")


if __name__ == "__main__":
    with open(where.out("packs.json")) as f:
        packs = json.load(f)
    every = {level(b) for v in packs.values() for b in v if b not in ALWAYS}
    fits = re.compile(sys.argv[1], re.I)
    for name in sorted(packs):
        if not fits.search(name):
            continue
        v = packs[name]
        always = [b for b in v if b in ALWAYS]
        here = sorted({level(b) for b in v if b not in ALWAYS})
        print("%-70s %10d  always:%s levels:%d/%d" % (name, max(v.values()), ",".join(always) or "-", len(here), len(every)),
              here if len(here) < 7 else "")
