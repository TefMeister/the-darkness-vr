"""run.py -- the Body tab's hooks run against THE GAME'S OWN arm solve, with no game (2026-12-28, DRK-039).

    python run.py [--port <src folder>] [--body <src folder>] [--keep]

What it does, all of it in a temporary folder (nothing of the game is ever written beside the sources):
  1. takes the game's hand step sub_821BF988, its arm solve sub_821EE4E0, the bone composer and every small function they
     call out of the build's generated code (D:/the-darkness-build, or DK_BUILD);
  2. compiles them with the port's real vr_hand_ik.cpp, vr_hand_poser_link.cpp, vr_body.cpp and vr_body_logic.cpp and
     test.cpp, which stands in for the rest of the port (the headset's poses, the fingers, the gun code) and for
     sub_821B8300, whose own calls reach too far into the game to be taken along;
  3. runs it on Jackie's arm bones: random poses, both arms, body.json read from a real file by the port's own Poll.
--port = where the port's other headers are (default: ../../src beside this file, else the repo's port-project/src),
--body = where the files under test are (default: ../../src). It reads the build folder and starts nothing in it.
"""
import json
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
BUILD = os.environ.get("DK_BUILD", "D:/the-darkness-build")
RECOMP = BUILD + "/src/DarknessRecomp"
GEN = RECOMP + "/generated/default"
SDK = BUILD + "/rexglue-sdk"
IMAGE = os.environ.get("DK_IMG", BUILD + "/unpacked/default.bin")
CLANG = os.environ.get("CLANG", "C:/Program Files/LLVM/bin/clang++.exe")
REPO_SRC = os.path.expanduser("~/github-backups/the-darkness-vr/dev-archive/port-project/src")
ROOTS = ["sub_821BF988", "sub_821EE4E0", "sub_82420678"]
UNDER_TEST = ["vr_hand_ik.cpp", "vr_hand_poser_link.cpp", "vr_body.cpp", "vr_body_logic.cpp"]
PORT_TOO = ["vr_pose_keys_logic.cpp"]
FLAGS = ("-DNOMINMAX -DREXGLUE_BUILD_CONFIG=\"Release\" -DREX_HAS_D3D12=1 -DSPDLOG_COMPILED_LIB -DSPDLOG_FMT_EXTERNAL "
         "-DWIN32_LEAN_AND_MEAN -D_CRT_SECURE_NO_WARNINGS -march=x86-64-v2 -O2 -DNDEBUG -std=gnu++23 -D_DLL -D_MT -msse4.1 "
         "-Wno-ignored-attributes").split(" ")
DEFINE = re.compile(r"^DEFINE_REX_FUNC\((\w+)\) \{")
CALL = re.compile(r"\b(sub_[0-9A-F]{8}|__(?:save|rest)\w+)\(ctx, base\)")


def arg(name, default):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default


def game_functions():
    """name -> its text, for the roots and everything they call"""
    where = {}
    for fn in os.listdir(GEN):
        if not re.match(r"darknessrecomp_recomp\.\d+\.cpp$", fn):
            continue
        with open(os.path.join(GEN, fn), encoding="utf-8", errors="replace") as f:
            for n, line in enumerate(f):
                m = DEFINE.match(line)
                if m:
                    where[m[1]] = (fn, n)
    got, todo = {}, list(ROOTS)
    while todo:
        name = todo.pop()
        if name in got:
            continue
        fn, start = where[name]
        body = []
        with open(os.path.join(GEN, fn), encoding="utf-8", errors="replace") as f:
            for n, line in enumerate(f):
                if n < start:
                    continue
                body.append(line)
                if line.startswith("}"):
                    break
        got[name] = "".join(body)
        todo += CALL.findall(got[name])
    return got


def main():
    body = os.path.abspath(arg("--body", os.path.join(HERE, "..", "..", "src")))
    port = os.path.abspath(arg("--port", body if os.path.exists(os.path.join(body, "vr_xr_head.h")) else REPO_SRC))
    out_build = RECOMP + "/out/build/win-amd64-release"
    inc = [body, port, RECOMP, RECOMP + "/src", GEN, SDK + "/include", out_build + "/rexglue-sdk/include"]
    inc += [SDK + "/thirdparty/" + d for d in ("simde", "simde/simde", "fmt/include", "spdlog/include", "tomlplusplus/include")]
    lib = SDK + "/out/win-amd64"
    with tempfile.TemporaryDirectory(prefix="dkbody_", ignore_cleanup_errors=True) as tmp:
        funcs = game_functions()
        with open(tmp + "/game.cpp", "w", encoding="utf-8") as f:
            f.write('#include "darknessrecomp_pch.h"\n')
            f.writelines("DECLARE_REX_FUNC(%s);\n" % n for n in sorted(funcs))
            f.writelines(funcs[n] + "\n" for n in sorted(funcs))
        print("the game's own functions taken along: %d" % len(funcs))
        objs = []
        for src in [tmp + "/game.cpp", os.path.join(HERE, "test.cpp")] + [os.path.join(body, s) for s in UNDER_TEST] + [os.path.join(port, s) for s in PORT_TOO]:
            obj = tmp + "/" + os.path.basename(src) + ".o"
            r = subprocess.run([CLANG, *FLAGS, *["-I" + i for i in inc], "-c", src, "-o", obj], capture_output=True, text=True, errors="replace")
            if r.returncode:
                sys.exit("does not build: %s\n%s" % (src, r.stderr[:4000]))
            objs.append(obj)
        exe = tmp + "/t.exe"
        r = subprocess.run([CLANG, *objs, lib + "/rexruntime.lib", lib + "/spdlog.lib", lib + "/fmt.lib", "-lmsvcrt", "-Xlinker", "/NODEFAULTLIB:libcmt", "-o", exe],
                           capture_output=True, text=True, errors="replace")
        if r.returncode:
            sys.exit("does not link:\n" + (r.stdout + r.stderr)[:4000])
        env = dict(os.environ, PATH=lib + ";" + os.environ["PATH"], DK_HANDS="1", DK_HANDS_ROT="1", DK_POSES="0", DK_POSER="0")
        env.pop("DK_VR_BODY", None)
        r = subprocess.run([exe, IMAGE, tmp + "/"], cwd=tmp, env=env, capture_output=True, text=True, errors="replace", timeout=300)
        print(r.stdout, end="")
        if r.stderr.strip():
            print(r.stderr[:2000])
        if r.returncode not in (0, 1):
            print("exit code %d" % r.returncode)
        sys.exit(r.returncode)


if __name__ == "__main__":
    main()
