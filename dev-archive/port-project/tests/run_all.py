"""run_all.py -- every number test of the port in one go, four at a time (2026-12-24). No game, no SDK.

    python run_all.py            all of them
    python run_all.py reload     only the folders whose name holds this word

Each folder's README.txt names its own build line ("  clang++ ... -o t.exe && ./t.exe"); this runs exactly that line, with
the programs built in a temporary folder instead of beside the sources. test_quest_controls.cpp has no folder and is built here.
A test passes when it builds, exits 0 and prints no line starting with FAIL. Exit code 0 = everything passed."""
import concurrent.futures as cf, os, re, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
CLANG = shutil.which("clang++") or r"C:\Program Files\LLVM\bin\clang++.exe"


def jobs(word):
    out = [("quest_controls", HERE, ["-std=c++20", "-O1", "test_quest_controls.cpp", "../src/vr_quest_controls.cpp"], [])]
    for d in sorted(os.listdir(HERE)):
        readme = os.path.join(HERE, d, "README.txt")
        if not os.path.exists(readme): continue
        for line in open(readme, encoding="utf-8", errors="replace"):
            m = re.match(r"\s+clang\+\+ (.*?) -o (\w+)\.exe && \./\w+\.exe ?(.*)", line)
            if m: out.append((d if m[2] == "t" else d + "/" + m[2], os.path.join(HERE, d), m[1].split(), ["OUT"] if m[3].strip() else []))
    return [j for j in out if word in j[0]]


def one(job):
    name, folder, args, extra = job
    with tempfile.TemporaryDirectory(prefix="dktest_") as tmp:
        exe = os.path.join(tmp, "t.exe")
        b = subprocess.run([CLANG] + args + ["-o", exe], cwd=folder, capture_output=True, text=True, errors="replace")
        if b.returncode: return name, False, "does not build: " + (b.stderr.strip().splitlines() or ["?"])[0][:200]
        try: r = subprocess.run([exe] + [tmp for _ in extra], cwd=folder, capture_output=True, text=True, errors="replace", timeout=60)
        except subprocess.TimeoutExpired: return name, False, "still running after 60 s"
        bad = [l.strip() for l in r.stdout.splitlines() if re.match(r"\s*FAIL\b", l)]
        last = (r.stdout.strip().splitlines() or ["(prints nothing)"])[-1]
        return name, r.returncode == 0 and not bad, (bad[0] if bad else last)[:200] + ("" if r.returncode == 0 else " (exit %d)" % r.returncode)


if __name__ == "__main__":
    todo = jobs(sys.argv[1] if len(sys.argv) > 1 else "")
    with cf.ThreadPoolExecutor(4) as pool: res = list(pool.map(one, todo))
    for name, ok, text in res: print("%-4s %-16s %s" % ("PASS" if ok else "FAIL", name, text))
    print("%d of %d pass" % (sum(r[1] for r in res), len(res)))
    sys.exit(0 if res and all(r[1] for r in res) else 1)
