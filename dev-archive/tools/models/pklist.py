"""Which file is in which pack: writes packs.json into the output folder (once; pkq.py asks it)."""
import collections
import glob
import json
import os

import where
import xdf

if __name__ == "__main__":
    packs = collections.defaultdict(dict)
    for path in sorted(glob.glob(os.path.join(where.PACKS, "*.XDF"))):
        try:
            files = xdf.parse(path)[0]
        except ValueError as x:
            print(x)
            continue
        for name, _first, _last, size in files:
            packs[name.lower()][os.path.basename(path)[:-4]] = size
    with open(where.out("packs.json"), "w") as f:
        json.dump(packs, f)
    print(len(packs), "files")
