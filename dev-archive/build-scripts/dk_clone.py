"""dk_clone.py -- make a new build folder from an existing one WITHOUT copying the game's data (2026-11-30).

    python dk_clone.py <from folder> <new folder> [<program file> ...]

Why: a build folder's `Assets` is a junction to the one shared copy of the game's data (`game-files` beside the build
folders, 6.8 GB). A plain folder copy (robocopy /E, Explorer) walks through the junction and makes a full real copy:
by 2026-11-30 that had happened 23 times, 156 GB, found when the drive ran full (Tefa: "running out of space i think").
This copies everything of ours (never `logs`, never through a junction), then makes the same junction in the new
folder, then copies the given program files (the fresh darknessrecomp.exe / .map) over it.
Refuses a new folder that already exists.
"""
import os, re, subprocess, sys

SHARED_NAME = "game-files"     # beside the build folders
DATA_NAME = "Assets"           # the junction inside each build folder
ROBOCOPY_OK_BELOW = 8          # robocopy's exit codes 0-7 are success


def main(argv):
    if len(argv) < 2:
        sys.exit(__doc__)
    src, dst = os.path.abspath(argv[0]), os.path.abspath(argv[1])
    shared = os.path.join(os.path.dirname(dst), SHARED_NAME)
    if os.path.exists(dst):
        sys.exit("refused: the new folder already exists")
    if not os.path.isdir(os.path.join(src, DATA_NAME)) or not os.path.isdir(shared):
        sys.exit("refused: no %s in the old folder, or no %s beside the new one" % (DATA_NAME, SHARED_NAME))
    # /XJ: never walk into a junction (the game's data); logs stay behind. 2026-12-02: and never into the data folder
    # by NAME either: build-test-b062 and build-home-xr-b062 turned out to hold a REAL copy of the data (not a
    # junction), /XJ let it through and a clone from b062 copied 7.2 GB and then stopped at the rmdir below.
    rc = subprocess.run(["robocopy", src, dst, "/E", "/XJ", "/XD", "logs", DATA_NAME, "/NFL", "/NDL", "/NJH", "/NJS", "/NP"]).returncode
    if rc >= ROBOCOPY_OK_BELOW:
        sys.exit("the copy failed (robocopy %d)" % rc)
    os.makedirs(os.path.join(dst, "logs"), exist_ok=True)
    link = os.path.join(dst, DATA_NAME)
    if os.path.isdir(link):          # /XJ leaves an empty folder where the junction was
        os.rmdir(link)
    if subprocess.run(["cmd", "/c", "mklink", "/J", link, shared], capture_output=True).returncode != 0:
        sys.exit("could not make the junction to the shared game data")
    for f in argv[2:]:
        subprocess.run(["cmd", "/c", "copy", "/y", os.path.abspath(f), dst], capture_output=True, check=True)
    ok = os.path.isfile(os.path.join(link, "default.xex"))
    if re.match(r"^build-home-xr-b\d+$", os.path.basename(dst)):   # 2026-12-28: b120 became the installed build this way, unnoticed
        print("NOTE: the Desktop icon starts the highest build-home-xr-bNNN: from now on that is THIS one. Not meant? End its name in -ready.")
    print("new build folder:", os.path.basename(dst), "| game data:", "shared (junction)" if ok else "NOT REACHED")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
