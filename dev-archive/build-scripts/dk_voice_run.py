"""dk_voice_run.py -- the Darkness speaking, measured in a running level: the game's screen effect on, off, ours (DRK-105).

    python dk_voice_run.py <ledger path> <tag> <way> [--rounds 2] [--shot <picture>] [--set name=value ...]

    way = base     nothing forced: the level as it is
          game     the game's own effect held up (fx.voice_force 1), drawn as the game draws it
          off      the effect held up, the game's drawing of it switched off, nothing in its place (veil.on 0)
          ours     the effect held up, the game's drawing off, our dark frame in its place (veil.on -1)
          look     nothing forced, our dark frame shown all the time (veil.on 1): only its own cost

The game stands in a level on the pretend headset, started with DK_PASS_LEDGER=<ledger path> on a drawing layer that
has SDK patches 26 and 29. This sets the switches, waits until the game's amount (fx.voice_seen) has stopped moving,
prints it with the flags, saves a picture when asked, and hands over to dk_card_run.py (the card's time per pass and
the rate). Run the ways in turns and end on base: the switches are left as the last way set them.
Compare only readings with the same draw count (the player's place can move by itself).
"""
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_kick as K  # noqa: E402

WAYS = {           # fx.voice_force, fx.voice_off, veil.on
    "base": ("0", "0", "-1"),
    "game": ("1", "0", "-1"),
    "off": ("1", "1", "0"),
    "ours": ("1", "1", "-1"),
    "look": ("0", "0", "1"),
}
ROUNDS = 2
STILL_S = 12.0     # the longest wait for the amount to stop moving
POLL_S = 0.5
SETTLE_S = 1.5     # after it stopped: a few frames drawn that way


def main(argv):
    if len(argv) < 4 or argv[3] not in WAYS:
        sys.exit(__doc__)
    path, tag, way = argv[1], argv[2], argv[3]
    rounds = argv[argv.index("--rounds") + 1] if "--rounds" in argv else str(ROUNDS)
    shot = argv[argv.index("--shot") + 1] if "--shot" in argv else ""
    force, off, veil = WAYS[way]
    K.put("fx.voice_force", force)
    K.put("fx.voice_off", off)
    K.put("veil.on", veil)
    for pair in [argv[i + 1] for i, word in enumerate(argv) if word == "--set"]:
        name, value = pair.split("=", 1)
        K.put(name, value)
    last, end = None, time.time() + STILL_S
    while time.time() < end:
        time.sleep(POLL_S)
        now = K.num("fx.voice_seen")
        if last is not None and abs(now - last) < 1e-4:
            break
        last = now
    time.sleep(SETTLE_S)
    print("way %s: fx.voice_seen = %.3f  fx.voice_flags = %d  fx.voice_hidden = %d  veil.level = %d  veil.uploads = %d  veil.refused = %d" % (
        way, K.num("fx.voice_seen"), int(K.num("fx.voice_flags")), int(K.num("fx.voice_hidden")), int(K.num("veil.level")),
        int(K.num("veil.uploads")), int(K.num("veil.refused"))), flush=True)
    K.hang_up()                      # the bridge serves one caller at a time: dk_card_run.py needs the line
    if shot:
        import dk_try
        dk_try.take_shot(shot)
        print("picture:", shot)
    return subprocess.run([sys.executable, os.path.join(HERE, "dk_card_run.py"), path, tag, "--rounds", rounds]).returncode


if __name__ == "__main__":
    sys.exit(main(sys.argv) or 0)
