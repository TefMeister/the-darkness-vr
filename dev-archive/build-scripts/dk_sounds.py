"""dk_sounds.py -- are the gun-handling sounds really heard? (DRK-079, port b135): the PC's own sound is recorded, not a counter read.

    python dk_sounds.py <build folder> [name name ...]      in a level on the pretend headset (dk_place.py ... --keep); about 110 s

  1  every name of the port's table has a number in this level (sound.ask_all, read from the log)
  2  each name played TIMES times: the loudness just after the call against just before it, in the recording of what the PC plays
     (above 1 kHz: the sea and the music sit below). HEARD = clearly louder every time
  3  a click put 200 units to one side and to the other: the louder ear changes
Needs the soundcard module and a sound device that is not switched off. Nothing recorded is kept."""
import glob
import os
import re
import sys
import time
import warnings

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import numpy as np  # noqa: E402
import soundcard as sc  # noqa: E402
from scipy.signal import butter, sosfilt  # noqa: E402
import dk_kick as K  # noqa: E402
import dk_moves as M  # noqa: E402

RATE = 48000
TIMES = 5
EACH_S = 1.2               # the longest one plays 0.6 s: sooner, and its tail counts as the silence before the next
BEFORE_S, AFTER_S = 0.20, 0.35
HEARD_DB = 3.0
SIDE_U = 200.0
warnings.filterwarnings("ignore")


def log_of(folder):
    return max(glob.glob(os.path.join(folder, "logs", "*.log")), key=os.path.getmtime)


def play(name, times=TIMES):
    """(loudness gained in dB for each play, left/right energy of the gained part)"""
    K.say("sound.try", name)
    speaker = sc.default_speaker()
    mic = sc.get_microphone(speaker.id, include_loopback=True)
    at, blocks = [], []
    with mic.recorder(samplerate=RATE, channels=2, blocksize=1024) as rec:
        rec.record(int(RATE * 0.3))
        n = 0
        for _ in range(times):
            a = rec.record(int(RATE * BEFORE_S))
            at.append(n + len(a))
            K.say("sound.try_now", 1)
            b = rec.record(int(RATE * (EACH_S - BEFORE_S)))
            blocks += [a, b]
            n += len(a) + len(b)
    x = sosfilt(butter(4, 1000, "highpass", fs=RATE, output="sos"), np.concatenate(blocks), axis=0)
    gains, ears = [], np.zeros(2)
    for t in at:
        quiet = np.mean(x[t - int(RATE * BEFORE_S * 0.9):t] ** 2, axis=0) + 1e-12
        win = int(RATE * 0.04)
        e = np.array([np.mean(x[i:i + win] ** 2, axis=0) for i in range(t, t + int(RATE * AFTER_S), win // 2)])
        top = e[np.argmax(e.sum(axis=1))]
        gains.append(10 * np.log10(top.sum() / quiet.sum()))
        ears += np.maximum(top - quiet, 0)
    return gains, ears


def main(argv):
    if not argv:
        sys.exit(__doc__)
    folder = os.path.abspath(argv[0])
    if not K.in_level():
        sys.exit("no level on the headset yet: nothing run")
    log = log_of(folder)
    size = os.path.getsize(log)
    K.say("sound.ask_all", 1)
    time.sleep(1.5)
    with open(log, encoding="utf-8", errors="replace") as f:
        f.seek(size)
        rows = re.findall(r"\[SOUND\] ask (\S+) (\w+) '([^']+)': number (-?\d+) \(list closed (-?\d+)\)", f.read())
    names = {}
    steps = {}
    for gun, step, name, n, bit in rows:
        names[name] = int(n)
        steps.setdefault((gun, step), []).append(int(n))
    print("1  %d names for %d steps; the level's list is %s" % (len(names), len(steps), "closed" if rows and rows[0][4] == "1" else "open"))
    M.check(steps and all(any(n > 0 for n in ns) for ns in steps.values()), "every step has a sound this level loaded")
    print("     not loaded here:", ", ".join(n for n, k in names.items() if k <= 0) or "none")
    names = [n for n, k in names.items() if k > 0]
    was = K.num("sound.loud")
    try:
        print("2  heard?  (the PC's own sound; dB gained above 1 kHz, each of %d plays)" % TIMES)
        quiet, _ = play("no_such_sound_at_all")
        print("     nothing played, for comparison: %s" % " ".join("%+.1f" % g for g in quiet))
        for name in argv[1:] or names:
            g, _ = play(name)
            M.check(np.median(g) > max(HEARD_DB, max(quiet)), "%-34s %s" % (name, " ".join("%+.1f" % x for x in g)))
        print("3  the side")
        ear = []
        for side in (-SIDE_U, SIDE_U):
            K.put("sound.side", side)
            _, e = play("wp_rel_sgcom_003")     # the dry click has no place of its own: the same in both ears
            ear.append(10 * np.log10((e[1] + 1e-12) / (e[0] + 1e-12)))
        M.check(abs(ear[0] - ear[1]) > 3.0, "right ear against left: %+.1f dB on one side, %+.1f dB on the other" % tuple(ear))
    finally:
        K.put("sound.side", 0)
        K.put("sound.loud", was)
        print("    ", K.vals("sound.played", "sound.opened", "sound.none", "sound.no_world", "sound.text"))
        K.hang_up()
        print("FAILS=%d" % M.g_fail)
    return M.g_fail


if __name__ == "__main__":
    sys.exit(1 if main(sys.argv[1:]) else 0)
