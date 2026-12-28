"""dk_kick.py -- the desk run for the app's Timings tab on the port: FIRE held on a frame, the recoil kick, the slide
(2026-12-28, DRK-039, port b120).

    python dk_kick.py <build folder> [g15 | g16 | g4 | g3 ...]     one gun (g<N> = give.item N), about 40 s
    python dk_kick.py <build folder> g4 --burst                    also a burst: is the later rounds' line moved?
    python dk_kick.py <build folder> g15 --hold 2                  only holds the shot on that frame for 25 s (a picture)

The game must be in a level on the pretend headset with VR Bench on (dk_place.py ... --keep). It speaks the app's own
words with no app open (evp.json's fire / fire_seq / fire_frame / fire_slow, kick.json) and reads evp_state.json and the
bridge. PASS / FAIL per line, FAILS=n at the end:
  1  an ordinary shot: the clock starts, the gun kicks (Village's built-in: 2.5 cm, 7 degrees at frame 2) and is home
     again; how far the GAME's own animation moved the slide is printed (kick.game_slide_max: decides who owns the slide)
  2  FIRE: armed, the next shot is held on the slider's frame; the hand moved with the gun; the slide is drawn back
  3  THE PROOF for "only the gun kicks, never the shot": a second round fired while held at the full kick. kick.undo_deg
     says how much was taken out, and shot.barrel_off reads what it read without a kick. That reading is the barrel
     against the controller's UP direction, so 90 is straight and a kick left in would read 83 (seen in the log's
     [SHOT] barrel lines, whose r0 is the gun as drawn)
  4  kick.json: this gun's own keys are used, and gone again when the file is
  5  a docked left hand rides the kick (long guns)
  6  LET GO runs out; PLAY SLOW is slow; the app gone lets go
kick.json as it was is put back. The controllers are freed at the end.
"""
import contextlib
import io
import json
import math
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.expanduser("~/github-backups/mcp-game-bridge-cubed/server"))
import bridge_client as B  # noqa: E402
import dk_moves as M  # noqa: E402
import dk_moves_all as A  # noqa: E402
import dk_shoot as G  # noqa: E402

UNITS_PER_CM = 0.3937
SETTLE_S = 0.6            # the link's poll (50 ms), a hand solve, the state file (250 ms)
TAP_S = 0.10              # one round
WATCH_S = 0.7             # a whole shot watched
SHOT_FRAMES_S = 0.8       # and it is over after this
BUILT_IN = (2.5, 0.6, 7.0)     # Village's kick at frame 2: cm back, cm up, degrees
OWN = {"keys": [[0, 0, 0, 0], [5, 4.0, 2.0, 20.0], [12, 0, 0, 0]]}
OWN_AT = 5
TOL_CM, TOL_DEG, TOL_U = 0.05, 0.1, 0.16     # ik.last is printed to a tenth of a unit
LINE_TOL_DEG = 0.6        # the barrel's own sway between two rounds
SLOW_PCT = 20.0
HELD_FRAMES = (1, 2, 4, 6, 8, 10, 12, 14, 18)     # one of them is near the furthest place of every gun's slide but the rifles'
BURST_S = 1.2
g_bridge = None


def vals(*names):
    global g_bridge
    if g_bridge is None:
        g_bridge = B.Bridge(B.resolve("darknessrecomp.exe"))
    r = g_bridge.request("get " + " ".join(names))
    out = {}
    for line in str(getattr(r, "text", r)).splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            out[k.strip()] = v.strip().strip('"')
    return out


def put(name, value):
    """through the SAME connection: the bridge serves one caller at a time, and dk_moves.bridge_set (a second process)
    failed silently while this script held the line (2026-12-28)"""
    vals("kick.on")
    g_bridge.request("set %s %s" % (name, value))
    got = num(name)
    if abs(got - float(value)) > 1e-3:
        sys.exit("%s could not be set to %s (reads %s)" % (name, value, got))


def say(name, value):
    """a value nobody reads back: a text, or a switch the port puts back to 0 itself"""
    vals("kick.on")
    g_bridge.request("set %s %s" % (name, value))


def hang_up():
    """let the bridge go: it serves one caller at a time, so a helper with a line of its own (dk_two_all's bring / get) waits
    for ever while this one is held (dk_slide_trace.py hung on it, 2026-12-28)"""
    global g_bridge
    if g_bridge is not None:
        g_bridge.close()
        g_bridge = None


def refill(what, least=5):
    """at least that many rounds in the gun: a dry gun fires nothing and its slide stands open (that failed two runs
    2026-12-28). A fresh gun is given in its place; the game's own reload button swaps to the other pistol while rounds are
    left, so it is no refill."""
    v = vals("reload.rounds", "gunmodel.gun")
    if int(v["reload.rounds"]) >= least:
        return True
    hang_up()
    with contextlib.redirect_stdout(io.StringIO()):
        A.T.bring(what)
        A.take_right_one(A.IS_TABLE.get(int(what[1:])))
    time.sleep(1.5)
    now = vals("reload.rounds", "gunmodel.gun")
    print("     a fresh gun: %s -> %s rounds" % (v["reload.rounds"], now["reload.rounds"]))
    return now["gunmodel.gun"] == v["gunmodel.gun"] and int(now["reload.rounds"]) >= least


def in_level(wait_s=60.0):
    """True once the game places the hands (touch.steps runs only in a level); a script that judges before that judges a
    loading screen (it happened twice on 2026-12-28)"""
    end = time.time() + wait_s
    while time.time() < end:
        a = num("touch.steps")
        time.sleep(0.5)
        if a > 0 and num("touch.steps") > a:
            hang_up()
            return True
        time.sleep(1.0)
    hang_up()
    return False


def num(name):
    try:
        return float(vals(name).get(name, "nan"))
    except ValueError:
        return float("nan")


def hands():
    t = vals("ik.last")["ik.last"]
    side = lambda s: [float(v) for v in re.search(r"(?:^| )" + s + r"\(([-\d. ]+)\)", t).group(1).split()]
    cam = side("cam")         # against the camera: the game sways it a little, and both hands with it (2026-12-28)
    return [a - c for a, c in zip(side("L"), cam)], [a - c for a, c in zip(side("R"), cam)]


def dist(a, b):
    return math.sqrt(sum((x - y) ** 2 for x, y in zip(a, b)))


HAND_PITCH = [0.0]          # where the right hand is held while the trigger is pulled, dk_shoot.hold's degrees (0 = steeply down, 85 = level)


def tap(secs=TAP_S):
    G.hold(0.0, HAND_PITCH[0], 0.0, 1.0)
    time.sleep(secs)
    G.hold(0.0, HAND_PITCH[0], 0.0)


def tick_rate(secs):
    a, t0 = num("kick.tick"), time.time()
    time.sleep(secs)
    b, t1 = num("kick.tick"), time.time()
    return (b - a) / (t1 - t0)


def near(a, b, tol):
    return abs(a - b) <= tol


def write(path, d):
    with open(path + ".new", "w") as f:
        json.dump(d, f)
    os.replace(path + ".new", path)


def main(argv):
    if not argv:
        sys.exit(__doc__)
    folder = os.path.join(os.path.abspath(argv[0]), "reframework", "data", "grip_zones")
    what = next((a for a in argv[1:] if re.fullmatch(r"g\d+", a)), "g15")
    only = float(argv[argv.index("--hold") + 1]) if "--hold" in argv else None
    kick_path = os.path.join(folder, "kick.json")
    kept = open(kick_path, "rb").read() if os.path.exists(kick_path) else None
    if kept is not None:
        os.remove(kick_path)
    want = A.IS_TABLE.get(int(what[1:]))
    if want is None or not A.take_right_one(want):     # carried already: asked for by its number, not given again
        A.T.bring(what)
    if want is not None and not A.take_right_one(want):
        sys.exit("%s did not come into the hand: nothing run" % what)
    G.hold(0.0, 0.0, 0.0)
    time.sleep(2.0)
    gun = str(int(num("gun.model_a")))
    print("=== %s: %s" % (what, vals("gunmodel.gun_text").get("gunmodel.gun_text", "?").split(":")[0]), flush=True)
    M.check(refill(what), "the gun has rounds to fire (%s of %s)" % tuple(vals("reload.rounds", "reload.size").values()))
    app = M.App(folder)
    seq = 0

    def fire(frame=0.0, slow=0.0):
        nonlocal seq
        seq += 1
        app.say(fire=True, fire_seq=float(seq), fire_frame=float(frame), fire_slow=float(slow))
        time.sleep(SETTLE_S)

    try:
        if only is not None:
            fire(only)
            tap()
            print("held:", M.state(folder).get("fire"), flush=True)
            time.sleep(25.0)
            return
        print("1  an ordinary shot")
        time.sleep(SETTLE_S)
        st = M.state(folder)
        M.check("timings" in st.get("tabs", []) and st.get("fire", {}).get("state") == "idle", "the state lists \"timings\" and says idle (%s)" % st.get("fire"))
        put("kick.game_slide_max", 0)
        shots = num("kick.shots")
        l0, r0 = hands()
        tap()
        top = {"kick.pitch": 0.0, "kick.back": 0.0, "gunmodel.rack_off": 0.0}
        looks, end = 0, time.time() + WATCH_S
        while time.time() < end:
            v = vals(*top)
            looks += 1
            for k in top:
                top[k] = max(top[k], float(v[k]))
        v = vals("kick.shots", "kick.in_shot", "kick.game_slide_max", "shot.barrel_off", "kick.undo_deg")
        rounds = float(v["kick.shots"]) - shots
        M.check(rounds >= 1, "the round started the clock (%d)" % rounds)
        M.check(top["kick.pitch"] > 0.5 * BUILT_IN[2] and top["kick.pitch"] <= BUILT_IN[2] + TOL_DEG,
                "the gun kicked: up to %.1f degrees, %.1f cm seen in %d looks (the built-in tops at 7, 2.5)" % (top["kick.pitch"], top["kick.back"], looks))
        M.check(v["kick.in_shot"] == "0" and near(num("kick.pitch"), 0, TOL_DEG), "and is home again")
        print("     the slide drawn back up to %.2f; THE GAME'S OWN animation moved it up to %s" % (top["gunmodel.rack_off"], v["kick.game_slide_max"]))
        plain_off = float(v["shot.barrel_off"])

        print("2  FIRE, held on a frame")
        fire(0)
        M.check(M.state(folder)["fire"]["state"] == "armed", "armed")
        tap()
        time.sleep(SETTLE_S)
        f = M.state(folder)["fire"]
        l1, r1 = hands()
        M.check(f["state"] == "held" and f["frame"] == 0, "the round is held on its first frame (%s)" % f)
        app.say(fire_frame=2.0)
        time.sleep(SETTLE_S)
        v = {k: float(x) for k, x in vals("kick.back", "kick.up", "kick.pitch", "gunmodel.rack_off", "kick.slide_back", "kick.frame").items()}
        M.check(near(v["kick.back"], BUILT_IN[0], TOL_CM) and near(v["kick.up"], BUILT_IN[1], TOL_CM) and near(v["kick.pitch"], BUILT_IN[2], TOL_DEG),
                "frame 2: %.2f cm back, %.2f cm up, %.1f degrees" % (v["kick.back"], v["kick.up"], v["kick.pitch"]))
        l2, r2 = hands()
        moved = dist(r1, r2) / UNITS_PER_CM
        M.check(near(dist(r1, r2), math.hypot(BUILT_IN[0], BUILT_IN[1]) * UNITS_PER_CM, TOL_U), "the right hand moved with it: %.1f cm (wanted 2.6)" % moved)
        M.check(dist(l1, l2) < TOL_U, "a left hand that is not on the gun stays where it is")
        print("     the slide on held frames (the game's own + what the port adds, against the gun's curve):")
        worst, furthest = 0.0, 0.0
        for frame in HELD_FRAMES:
            app.say(fire_frame=float(frame))
            time.sleep(SETTLE_S)
            v = {k: float(x) for k, x in vals("kick.game_slide", "gunmodel.rack_off", "kick.slide_back").items()}
            drawn = v["kick.game_slide"] + v["gunmodel.rack_off"]
            worst, furthest = max(worst, abs(drawn - v["kick.slide_back"])), max(furthest, drawn)
            print("       frame %2d: %.2f %+.2f = %.2f, the curve says %.2f" % (frame, v["kick.game_slide"], v["gunmodel.rack_off"], drawn, v["kick.slide_back"]))
        M.check(worst < TOL_U, "the slide stands on the held frame's place (worst %.2f off, furthest %.2f)" % (worst, furthest))
        flash = num("kick.flash_held")
        time.sleep(0.3)
        print("     the flash's thin wisps (not the bright burst) drawn on the held frame: %d times in 0.3 s" % (num("kick.flash_held") - flash))

        print("3  the shot's line")
        app.say(fire_frame=0.0)
        time.sleep(SETTLE_S)
        tap()
        time.sleep(0.4)
        still = vals("shot.barrel_off", "kick.undo_deg", "shot.set")
        app.say(fire_frame=2.0)
        time.sleep(SETTLE_S)
        tap()
        time.sleep(0.4)
        full = vals("shot.barrel_off", "kick.undo_deg", "kick.undo_cm", "shot.set")
        M.check(float(full["shot.set"]) > float(still["shot.set"]), "a round was fired at the full kick")
        M.check(near(float(full["kick.undo_deg"]), BUILT_IN[2], TOL_DEG), "the kick was taken out of it: %s degrees, %s cm at the muzzle" % (full["kick.undo_deg"], full["kick.undo_cm"]))
        M.check(near(float(full["shot.barrel_off"]), float(still["shot.barrel_off"]), LINE_TOL_DEG),
                "THE PROOF: barrel against the controller's up %s degrees at full kick, %s with none (ordinary shot %.2f; a kick left in: 83)" % (full["shot.barrel_off"], still["shot.barrel_off"], plain_off))

        print("4  kick.json")
        write(kick_path, {"default": {"keys": [[0, 0, 0, 0], [5, 1, 1, 1], [9, 0, 0, 0]]}, gun: OWN})
        app.say(fire_frame=float(OWN_AT))
        time.sleep(SETTLE_S)
        v = {k: float(x) for k, x in vals("kick.back", "kick.up", "kick.pitch").items()}
        M.check(near(v["kick.back"], 4.0, TOL_CM) and near(v["kick.up"], 2.0, TOL_CM) and near(v["kick.pitch"], 20.0, TOL_DEG), "this gun's own keys, not default's (%s)" % v)
        write(kick_path, {"default": {"keys": [[0, 0, 0, 0], [5, 1, 1, 1], [9, 0, 0, 0]]}})
        time.sleep(SETTLE_S)
        M.check(near(num("kick.back"), 1.0, TOL_CM), "a gun without its own uses default")
        os.remove(kick_path)
        app.say(fire_frame=2.0)
        time.sleep(SETTLE_S)
        M.check(near(num("kick.back"), BUILT_IN[0], TOL_CM), "no file: the built-in again")

        zones = [m.get("row") for m in M.state(folder).get("partmoves", [])]
        if want is not None and want >= 5:
            print("5  a docked left hand rides the kick (rows with a move: %s)" % zones)
            app.say(puppet=True, lg=True, zone="grip", fire_frame=0.0)
            time.sleep(1.2)
            la, ra = hands()
            app.say(fire_frame=2.0)
            time.sleep(SETTLE_S)
            lb, rb = hands()
            M.check(dist(la, lb) > 0.8, "the left hand moved with the gun: %.1f cm" % (dist(la, lb) / UNITS_PER_CM))
            M.check(near(dist(la, ra), dist(lb, rb), TOL_U), "and kept its place on it (%.2f and %.2f from the right hand)" % (dist(la, ra), dist(lb, rb)))
            app.say(puppet=False, lg=False, zone="")

        print("6  let go, slow, the app gone")
        app.say(fire=False)
        time.sleep(SHOT_FRAMES_S)
        f = M.state(folder)["fire"]
        M.check(f["state"] == "idle" and num("kick.in_shot") == 0, "LET GO: it ran out (%s)" % f)
        app.say(fire=False)
        refill(what)
        fire(0, SLOW_PCT)
        t0 = time.time()
        tap()
        time.sleep(0.3)
        f = M.state(folder)["fire"]
        M.check(f["state"] == "slow", "PLAY SLOW: slow (%s)" % f)
        scale, rate = num("kick.scale"), tick_rate(0.6)
        M.check(near(scale, SLOW_PCT / 100.0, 0.001) and near(rate, 30.0 * SLOW_PCT / 100.0, 2.5), "THE WHOLE GAME: its time scale %.2f, %.1f ticks a second (30 in play)" % (scale, rate))
        while num("kick.in_shot") == 1 and time.time() - t0 < 5.0:
            time.sleep(0.02)
        took = time.time() - t0
        want_s = num("kick.frames") / 60.0 / (SLOW_PCT / 100.0)
        M.check(abs(took - want_s) < 0.45, "a shot of %d frames took %.1f s at 20 %% (%.1f wanted)" % (num("kick.frames"), took, want_s))
        time.sleep(0.5)
        scale, rate = num("kick.scale"), tick_rate(0.6)
        M.check(near(scale, 1.0, 0.001) and rate > 26.0, "and the game is at its own speed again: %.2f, %.1f ticks a second" % (scale, rate))
        fire(2)
        tap()
        time.sleep(SETTLE_S)
        held = M.state(folder)["fire"]["state"]
        app.stop()
        os.remove(app.path)
        time.sleep(3.5)
        M.check(held == "held" and num("kick.state") == 0, "the app gone while held: let go")

        if "--burst" in argv:
            print("7  a burst: each round's line, before the gun's own spread")
            seen, offs = num("kick.shots"), []
            G.hold(0.0, 0.0, 0.0, 1.0)
            end = time.time() + BURST_S
            while time.time() < end:
                v = vals("kick.shots", "kick.undo_deg", "shot.barrel_off")
                if float(v["kick.shots"]) != seen:
                    seen = float(v["kick.shots"])
                    v = vals("kick.shots", "kick.undo_deg", "shot.barrel_off")     # the shot's own readings are in by now
                    offs.append((float(v["kick.undo_deg"]), float(v["shot.barrel_off"]) - plain_off))
            G.hold(0.0, 0.0, 0.0)
            for undo, off in offs:
                print("     kick taken out %5.2f degrees, the line is off by %+.2f" % (undo, off))
            worst = max([abs(o) for _, o in offs] or [99.0])
            M.check(len(offs) > 2 and worst < LINE_TOL_DEG, "no round of %d left more than %.1f degrees off the controller's line (worst %.2f)" % (len(offs), LINE_TOL_DEG, worst))
    finally:
        app.stop()
        G.main(["pass"])
        if os.path.exists(app.path):
            os.remove(app.path)
        if kept is not None:
            with open(kick_path, "wb") as f:
                f.write(kept)
        elif os.path.exists(kick_path):
            os.remove(kick_path)
        print("FAILS=%d" % M.g_fail, flush=True)
    return M.g_fail


if __name__ == "__main__":
    sys.exit(1 if main(sys.argv[1:]) else 0)
