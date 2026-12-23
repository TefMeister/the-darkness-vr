"""dk_moves.py -- the first run of "Moves" (DRK-039, port b088, 2026-12-22): a gun's moving part played frame by frame
with the hand keyed along it, driven the way Enhanced VR Presence drives it, with no app open.

    python dk_moves.py <build folder>            the whole check, PASS / FAIL per line, exit 0 only when all pass
    python dk_moves.py <build folder> --hold S   the same, and each played frame is held S seconds (for pictures)

The game must be in a level with the pistol in the right hand and the robot's hands running (dk_evp_start.bat's steps
1 to 4, without the app). This script then speaks the app's own words:
  evp.json     rewritten every 30 ms: "puppet", "lg", "zone", "move", "step" (Link.cs SayNow)
  tracks.json  the keys of the gun in hand (Tracks.cs WriteKeys); the file that was there is put back at the end
and reads what the port answers: evp_state.json ("partmoves", "part", "step") and the bridge's moves.* / slide.back /
evp.* / gunmodel.* values. Nothing here touches rounds, saves or the game's own files.

What each line proves (the numbers are in the port's world units, 39.37 a metre):
  1  the state file names the slide's row "part" -> "rack" and the well's row "well" -> "mag-pull"
  2  the rack with NO keys: frame 0 / 30 / 60 = the slide 0 / half / all of slide.travel back, the hand the same way
  3  the rack WITH keys: the hand is shifted by the key's place and turned by its turn; between keys half of both
  4  the magazine's pull: frame 0 = no shift, frame 30 (of 30 here: its own step count) = one magazine length down
  5  a hold key on the well (a move that is neither): the hand shifted by frame 0's key, nothing pulled
  6  the fingers per key (2026-12-22): two hand-made pose files a move apart ("<gun> @ slide" and "... @ 60"): the
     joint at frame 0 / 30 / 60 is the first file's, half way, the last file's; then THE MOVING SWEEP: the slider run
     end to end without a stop, the fingers on their target at every look (poses.key_lag); then the magazine's pull.
     Finger collision is off for this group and put back; any real pose file written over is put back too
     2026-12-23 (b093): the part and the magazine are checked as DRAWN on the model too (gunmodel.rack_off / mag_off, the
     bones gunmodel.rack_bone / mag_bone), for the gun in hand's own row of the table. A gun with no magazine row in the
     app (every long gun) gets a short check of its handle, bolt or pump only (group L), then 7.
  7  the app gone (evp.json no longer rewritten): the hand is let go within 3 s, the slide home, no move
"""
import json, math, os, subprocess, sys, threading, time

BRIDGE = os.path.join(os.path.expanduser("~"), "github-backups", "mcp-game-bridge-cubed", "tools", "bridge_cli.py")
BEAT_S = 0.03                 # the app's own beat
SETTLE_S = 0.9                # after a change: several polls (50 ms) and hand solves, and a state write (250 ms)
STALE_WAIT_S = 3.2            # the port lets go 2 s after the last rewrite
UNITS_PER_M = 39.37
# vr_gun_table.cpp's rows by index (gunmodel.gun): the bone pulled back, the magazine's bone, the magazine's length (units)
PARTS = {0: (2, 4, 4.3), 1: (3, 4, 4.4), 2: (2, 3, 3.5),                      # 1911, .50, SO2
         5: (2, 3, 7.4), 6: (3, -1, 0.0), 7: (1, 2, 4.7), 8: (3, 2, 6.5), 9: (3, 2, 4.3), 10: (2, -1, 0.0)}   # the long guns
TOL_U = 0.06                  # world units (1.5 mm)
TOL_DEG = 1.0
# the test's own keys (metres in the gun's axes: x left, y up, z forward; degrees)
RACK_KEYS = [(0, (0.0, 0.0, 0.0), (0, 0, 0)), (30, (0.01, 0.02, 0.0), (0, 0, 0)), (60, (0.0, 0.03, -0.01), (0, 40, 0))]
MAG_STEPS = 30
HOLD_KEY = (0.015, -0.01, 0.02)
HOLD_MOVE = "hold-well"
RACK_STEPS = 60               # the rack move's frames in this test
RACK_BETWEEN = 45.0           # a frame half way between the keys at 30 and 60
RACK_BETWEEN_TURN_DEG = 20.0  # and half of the last key's 40 degrees
STATE_TRIES = 20              # the state file is swapped in whole: a read that meets the swap is tried again
STATE_RETRY_S = 0.05
SAME = 0.1                    # two whole-number readouts are the same within this
P_TOL = 0.01                  # the pulled share
STEP_TOL = 0.5                # a frame number in the state file
READ_EXTRA_S = 0.5            # after tracks.json changed: one more poll for the port to read it
DOWN_SHARE = 0.8              # the magazine's pull must be at least this much straight down the handle
# the port's readouts (vr_one_gun.h): moves.which, moves.by, moves.zone, dock.docked
WHICH_NONE, WHICH_RACK, WHICH_MAG, WHICH_HOLD = -1, 0, 1, 2
BY_APP = 1
ZONE_WELL = 2
NOT_DOCKED = 0
# group 6, the fingers per key: the hand-made poses (degrees) and the moving sweep
POSE_REST_DEG = 10.0          # the left index finger's middle joint in the spot's own file (frame 0)
POSE_PULLED_DEG = 70.0        # ... and in the last key's file
POSE_KNUCKLE_DEG = 20.0       # the finger's other two joints, the same in every file
POSE_TIP_DEG = 15.0
LJ_INDEX2_Z = 5               # "lj": joint 1 (Index 2), its z
SWEEP_ONE_WAY_S = 2.0         # the slider from one end to the other
SWEEP_LEAD_S = 0.5            # the sweep runs this long before the first look (the 0.12 s ease into the move is over)
SWEEP_LOOKS = 8               # looks at the readouts during the sweep (each takes a moment: they land on different frames)
SWEEP_LAG_DEG = 0.3           # shown against target; restarting the ease at every change leaves a degree or more
SWEEP_MOVED_SHARE = 0.3       # the looks must have met different frames
SWEEP_MOVED_DEG = 10.0
NO_READING = 999.0            # printed for a readout the bridge did not answer

g_fail = 0
g_pose_kept = {}              # pose files this script wrote over -> what was there (None = nothing)


def check(ok, what):
    global g_fail
    print("  %s %s" % ("PASS" if ok else "FAIL", what))
    if not ok:
        g_fail += 1


def bridge_get(name):
    r = subprocess.run([sys.executable, BRIDGE, "darknessrecomp.exe", "get", name], capture_output=True, text=True)
    out = r.stdout.strip()
    if not out.startswith(name + "="):
        return None
    try:
        return float(out.split("=", 1)[1])
    except ValueError:
        return None


class App:
    """the app's voice: evp.json rewritten in place on a beat until stopped"""

    def __init__(self, folder):
        self.path = os.path.join(folder, "evp.json")
        self.words = {"puppet": False, "fly": False, "lg": False, "move": "", "zone": "", "step": 0.0, "cmd": "", "cmd_seq": 0.0,
                      "fire": False, "fire_seq": 0.0, "fire_frame": 0.0, "fire_slow": 0.0}
        self.lock = threading.Lock()
        self.on = True
        self.thread = threading.Thread(target=self.beat, daemon=True)
        self.thread.start()

    def beat(self):
        while self.on:
            with self.lock:
                text = json.dumps(self.words)
            try:
                with open(self.path, "w") as f:
                    f.write(text)
            except OSError:
                pass
            time.sleep(BEAT_S)

    def say(self, **kw):
        with self.lock:
            self.words.update(kw)

    def stop(self):
        self.on = False
        self.thread.join(1.0)


def state(folder):
    for _ in range(STATE_TRIES):
        try:
            with open(os.path.join(folder, "evp_state.json")) as f:
                return json.load(f)
        except (OSError, ValueError):
            time.sleep(STATE_RETRY_S)
    return {}


def near(a, b, tol):
    return a is not None and abs(a - b) <= tol


def rows_of(pos_m):
    """the port's rows right, back, up (world units) of a place in the gun's axes (metres)"""
    return (-pos_m[0] * UNITS_PER_M, -pos_m[2] * UNITS_PER_M, pos_m[1] * UNITS_PER_M)


def hand():
    return tuple(bridge_get("moves.hand_" + k) for k in ("right", "back", "up"))


def hand_is(want, tol=TOL_U):
    got = hand()
    ok = all(near(g, w, tol) for g, w in zip(got, want))
    return ok, "hand %s, wanted %s" % (" ".join("%.2f" % (g if g is not None else float("nan")) for g in got), " ".join("%.2f" % w for w in want))


def bridge_set(name, value):
    subprocess.run([sys.executable, BRIDGE, "darknessrecomp.exe", "set", name, str(value)], capture_output=True, text=True)


def put_back(path, was):
    """a pose file as it was before this script (None = there was none)"""
    try:
        if was is None:
            if os.path.exists(path):
                os.remove(path)
        else:
            with open(path, "wb") as f:
                f.write(was)
    except OSError:
        pass


def pose_file(guns_dir, name, curl_deg):
    """a hand-made pose file: the left index finger's three joints, the middle one curled curl_deg; the file that was
    there is remembered once and put back at the end"""
    path = os.path.join(guns_dir, name + ".json")
    if path not in g_pose_kept:
        was = None
        if os.path.exists(path):
            with open(path, "rb") as f:
                was = f.read()
        g_pose_kept[path] = was
    joints = {"L_IndexF1": [0.0, 0.0, POSE_KNUCKLE_DEG], "L_IndexF2": [0.0, 0.0, curl_deg], "L_IndexF3": [0.0, 0.0, POSE_TIP_DEG]}
    with open(path + ".new", "w") as f:
        json.dump({"joints": joints}, f)
    os.replace(path + ".new", path)


def curl(folder):
    """the left index finger's middle joint as drawn (the state file's "lj": 15 joints x y z, Index 1-3 first)"""
    lj = state(folder).get("lj")
    return lj[LJ_INDEX2_Z] if lj and len(lj) > LJ_INDEX2_Z else None


def fingers_per_key(app, folder, guns_dir, gun, tracks, settle):
    """group 6: two hand-made pose files a move apart, the joint read back still and WHILE the slider moves"""
    st = state(folder)
    name = st.get("gunname", "")
    spots = {m.get("row"): m.get("spot") for m in st.get("partmoves", [])}
    check(bool(name) and spots.get("part") == "slide" and bool(spots.get("well")), "the state file names the gun (%r) and each move's spot (%s)" % (name, spots))
    if not name or not spots.get("part") or not spots.get("well"):
        return
    os.makedirs(guns_dir, exist_ok=True)
    slide = "%s @ %s" % (name, spots["part"])
    pose_file(guns_dir, slide, POSE_REST_DEG)
    pose_file(guns_dir, "%s @ %d" % (slide, RACK_STEPS), POSE_PULLED_DEG)
    # three keys; the one at 30 has no pose file: it keys the hand's place only and the fingers pass straight through it
    tracks({gun: {"rack": {"steps": RACK_STEPS, "keys": [{"at": a, "pos": [0, 0, 0]} for a in (0, RACK_STEPS // 2, RACK_STEPS)]}}})
    app.say(puppet=True, lg=True, zone="part", move="rack", step=0.0)
    settle(READ_EXTRA_S)
    check(state(folder).get("lspot") == spots["part"], "the hand's spot on the slide is the row's own word (%r)" % state(folder).get("lspot"))
    check(near(bridge_get("poses.keys"), 1, SAME), "one key pose file is in memory for the slide's rack (poses.keys %s)" % bridge_get("poses.keys"))
    mid = (POSE_REST_DEG + POSE_PULLED_DEG) / 2.0
    for step, want in ((0.0, POSE_REST_DEG), (RACK_STEPS / 2.0, mid), (float(RACK_STEPS), POSE_PULLED_DEG)):
        app.say(step=step)
        settle()
        got = curl(folder)
        check(near(got, want, TOL_DEG), "frame %d, still: the joint at %s degrees (wanted %.0f; keys %s to %s, share %s)"
              % (step, "%.1f" % got if got is not None else "nothing", want, bridge_get("poses.key_lo"), bridge_get("poses.key_hi"), bridge_get("poses.key_k")))
    # THE MOVING SWEEP: the slider run from the last frame to the first and back without a stop. A still slider cannot
    # show a blend that waits for the target to stand still; here the fingers must be on their target at every look.
    solves_before = bridge_get("poses.key_solves")
    stop = threading.Event()

    def sweep():
        t0 = time.time()
        while not stop.is_set():
            phase = ((time.time() - t0) / SWEEP_ONE_WAY_S) % 2.0
            app.say(step=RACK_STEPS * (1.0 - phase if phase < 1.0 else phase - 1.0))
            time.sleep(BEAT_S)

    runner = threading.Thread(target=sweep, daemon=True)
    runner.start()
    time.sleep(SWEEP_LEAD_S)
    lags, shares, curls = [], [], []
    for _ in range(SWEEP_LOOKS):
        lags.append(bridge_get("poses.key_lag"))
        shares.append(bridge_get("poses.key_k"))
        curls.append(curl(folder))
    stop.set()
    runner.join(1.0)
    seen = [c for c in curls if c is not None]
    check(len(shares) == SWEEP_LOOKS and None not in shares and max(shares) - min(shares) > SWEEP_MOVED_SHARE,
          "the sweep really moved the frame (the upper key's share seen from %s to %s)" % (min(s or 0 for s in shares), max(s or 0 for s in shares)))
    check(None not in lags and max(lags) <= SWEEP_LAG_DEG, "WHILE MOVING the fingers are on their target at every look (behind by at most %s degrees; allowed %.1f)"
          % (max(l if l is not None else NO_READING for l in lags), SWEEP_LAG_DEG))
    check(len(seen) == SWEEP_LOOKS and max(seen) - min(seen) > SWEEP_MOVED_DEG and min(seen) > POSE_REST_DEG - TOL_DEG and max(seen) < POSE_PULLED_DEG + TOL_DEG,
          "WHILE MOVING the joint as drawn moves between the two poses (seen %s)" % " ".join("%.0f" % c for c in seen))
    after = bridge_get("poses.key_solves")
    check(after is not None and solves_before is not None and after > solves_before, "the fingers came from the keys on %s hand solves of the sweep"
          % (int(after - solves_before) if after is not None and solves_before is not None else "no"))
    # the magazine's pull: its spot is the port's own word, which the app takes from the row since 2026-12-22
    well = "%s @ %s" % (name, spots["well"])
    pose_file(guns_dir, well, POSE_REST_DEG)
    pose_file(guns_dir, "%s @ %d" % (well, MAG_STEPS), POSE_PULLED_DEG)
    tracks({gun: {"mag-pull": {"steps": MAG_STEPS, "keys": [{"at": 0, "pos": [0, 0, 0]}, {"at": MAG_STEPS, "pos": [0, 0, 0]}]}}})
    app.say(zone="well", move="mag-pull", step=MAG_STEPS / 2.0)
    settle(READ_EXTRA_S)
    got = curl(folder)
    check(near(got, mid, TOL_DEG) and state(folder).get("lspot") == spots["well"],
          "the magazine's pull, frame %d of %d: the joint half way (%s, wanted %.0f), the hand's spot %r" % (MAG_STEPS // 2, MAG_STEPS, "%.1f" % got if got is not None else "nothing", mid, state(folder).get("lspot")))
    app.say(step=0.0)
    settle()


def drawn(name, want):
    """a part as the model was last drawn with it (gunmodel.*)"""
    got = bridge_get("gunmodel." + name)
    return near(got, want, TOL_U), "%s %.2f, wanted %.2f" % (name, got if got is not None else float("nan"), want)


def long_gun(app, row, travel, settle):
    """group L: a long gun's handle, bolt or pump pulled by the app's rack, and drawn so"""
    print("L  the %s's row: the part pulled, and drawn pulled" % row)
    app.say(puppet=True, lg=True, zone=row, move="rack", step=0.0)
    settle()
    check(near(bridge_get("moves.which"), WHICH_RACK, SAME), "the app's hand is on it and plays the rack")
    ok, said = drawn("rack_off", 0.0)
    check(ok, "frame 0: drawn at rest (%s)" % said)
    before = bridge_get("gunmodel.rack_draws")
    for share in (0.5, 1.0):
        app.say(step=share * RACK_STEPS)
        settle()
        ok_hand, said_hand = hand_is((0.0, share * travel, 0.0))
        ok, said = drawn("rack_off", share * travel)
        check(ok and ok_hand, "frame %d: %s; %s" % (share * RACK_STEPS, said, said_hand))
    after = bridge_get("gunmodel.rack_draws")
    check(before is not None and after is not None and after > before, "drawn moved (%s -> %s draws)" % (before, after))


def main(argv):
    if not argv:
        sys.exit(__doc__)
    guns_dir = os.path.join(os.path.abspath(argv[0]), "reframework", "data", "hand_poser", "guns")
    folder = os.path.join(os.path.abspath(argv[0]), "reframework", "data", "grip_zones")
    hold = float(argv[argv.index("--hold") + 1]) if "--hold" in argv else 0.0
    tracks_path = os.path.join(folder, "tracks.json")
    kept = None
    if os.path.exists(tracks_path):
        with open(tracks_path, "rb") as f:
            kept = f.read()
    gun = bridge_get("gun.model_a")
    if not gun:
        sys.exit("no gun in the right hand (gun.model_a 0, or the bridge does not answer): nothing run")
    gun = str(int(gun))
    travel = bridge_get("slide.travel")
    table = int(bridge_get("gunmodel.gun") if bridge_get("gunmodel.gun") is not None else -1)
    if table not in PARTS:
        sys.exit("table gun %d has no moving part (a revolver, the Mauser, or not in the table): nothing run" % table)
    rack_bone, mag_bone, mag_length = PARTS[table]
    print("gun %s in the right hand, slide.travel %.2f" % (gun, travel))
    app = App(folder)
    try:
        def tracks(d):
            with open(tracks_path + ".new", "w") as f:
                json.dump(d, f)
            os.replace(tracks_path + ".new", tracks_path)

        def settle(extra=0.0):
            time.sleep(SETTLE_S + extra + hold)

        tracks({})
        settle()
        print("1  what the port offers")
        st = state(folder)
        pm = {m.get("row"): m.get("move") for m in st.get("partmoves", [])}
        check(near(bridge_get("gunmodel.rack_bone"), rack_bone, SAME) and near(bridge_get("gunmodel.mag_bone"), mag_bone, SAME),
              "table gun %d: bone %d is pulled back, bone %d is the magazine" % (table, rack_bone, mag_bone))
        if "well" not in pm:
            row = "grip" if pm.get("grip") == "rack" else "part"
            check(pm.get(row) == "rack", "the state file names a rack for this gun (it says %s)" % pm)
            long_gun(app, row, bridge_get("moves.pump_travel") if row == "grip" else travel, settle)
            app.stop()
            time.sleep(STALE_WAIT_S)
            check(near(bridge_get("moves.which"), WHICH_NONE, SAME) and drawn("rack_off", 0.0)[0], "3 s after the last word: no move, drawn at rest")
            print("FAILS=%d" % g_fail)
            return 1 if g_fail else 0
        check(pm.get("part") == "rack" and pm.get("well") == "mag-pull", "the state file names part -> rack and well -> mag-pull (it says %s)" % pm)
        check(st.get("part", {}).get("by") == "none" and not st.get("part", {}).get("ok"), "nobody pulls a part yet")

        print("2  the rack with no keys")
        app.say(puppet=True, lg=True, zone="part", move="rack", step=0.0)
        settle()
        check(near(bridge_get("moves.which"), WHICH_RACK, SAME) and near(bridge_get("moves.by"), BY_APP, SAME), "the app's hand is on the slide and plays the rack")
        check(near(bridge_get("slide.back"), 0.0, TOL_U), "frame 0: the slide at rest")
        for step in (RACK_STEPS / 2.0, float(RACK_STEPS)):
            share = step / RACK_STEPS
            app.say(step=step)
            settle()
            back = bridge_get("slide.back")
            ok, said = hand_is((0.0, share * travel, 0.0))
            ok_drawn, said_drawn = drawn("rack_off", share * travel)
            check(ok_drawn, "frame %d: the slide is DRAWN there on the model (%s)" % (step, said_drawn))
            check(near(back, share * travel, TOL_U) and ok, "frame %d: the slide %.2f back (wanted %.2f), %s" % (step, back if back is not None else -1, share * travel, said))
        st = state(folder)
        part = st.get("part", {})
        check(part.get("ok") is True and part.get("by") == "app" and near(part.get("p"), 1.0, P_TOL) and near(st.get("step"), float(RACK_STEPS), STEP_TOL)
              and st.get("steps") == RACK_STEPS and st.get("move") == "rack", "the state file: pulled 100 %% by the app, frame 60 of 60 (it says %s, step %s of %s)" % (part, st.get("step"), st.get("steps")))

        print("3  the rack with keys")
        tracks({gun: {"rack": {"steps": RACK_STEPS, "keys": [{"at": a, "pos": list(p), "rot": list(r)} for a, p, r in RACK_KEYS]}}})
        settle(READ_EXTRA_S)
        check(near(bridge_get("evp.rack_keys"), len(RACK_KEYS), SAME), "the port read three keys for this gun's rack")
        for step in (RACK_STEPS / 2.0, RACK_BETWEEN, float(RACK_STEPS)):
            app.say(step=step)
            settle()
            if step == RACK_BETWEEN:
                pos = tuple((a + b) / 2.0 for a, b in zip(RACK_KEYS[1][1], RACK_KEYS[2][1]))
                turn = RACK_BETWEEN_TURN_DEG
            else:
                key = [k for k in RACK_KEYS if k[0] == step][0]
                pos, turn = key[1], float(key[2][1])
            r = rows_of(pos)
            ok, said = hand_is((r[0], r[1] + step / RACK_STEPS * travel, r[2]))
            got_turn = bridge_get("moves.key_turn")
            check(ok and near(got_turn, turn, TOL_DEG), "frame %d: %s; turned %.1f degrees (wanted %.1f)" % (step, said, got_turn if got_turn is not None else -1, turn))

        print("4  the magazine's pull")
        tracks({gun: {"mag-pull": {"steps": MAG_STEPS, "keys": [{"at": 0, "pos": [0, 0, 0]}, {"at": MAG_STEPS, "pos": [0, 0, 0]}]}}})
        app.say(zone="well", move="mag-pull", step=0.0)
        settle(READ_EXTRA_S)
        moved_before = bridge_get("gunmodel.moved")
        check(near(bridge_get("moves.which"), WHICH_MAG, SAME) and near(bridge_get("moves.zone"), ZONE_WELL, SAME), "the app's hand is on the well and plays the magazine's pull")
        ok, said = hand_is((0.0, 0.0, 0.0))
        check(ok and near(bridge_get("slide.back"), 0.0, TOL_U), "frame 0: seated, no shift, the slide home again (%s)" % said)
        app.say(step=float(MAG_STEPS))
        settle()
        got = hand()
        length = math.sqrt(sum((g or 0.0) ** 2 for g in got))
        check(near(length, mag_length, TOL_U) and (got[2] or 0.0) < -DOWN_SHARE * mag_length,
              "frame %d of %d: the hand one magazine length (%.2f) from the well, down the handle (hand %s)" % (MAG_STEPS, MAG_STEPS, length, " ".join("%.2f" % (g or 0.0) for g in got)))
        st = state(folder)
        check(st.get("steps") == MAG_STEPS and st.get("part", {}).get("joint") == "magazine", "the state file: the magazine, %s frames" % st.get("steps"))
        moved_after = bridge_get("gunmodel.moved")
        check(moved_after is not None and moved_before is not None and moved_after > moved_before,
              "the pistol's own magazine was drawn moved (gunmodel.moved %s -> %s)" % (moved_before, moved_after))
        ok, said = drawn("mag_off", mag_length)
        check(ok, "and it is DRAWN this gun's own magazine length out (%s)" % said)

        print("5  a hold key (a part that does not move)")
        tracks({gun: {HOLD_MOVE: {"steps": RACK_STEPS, "keys": [{"at": 0, "pos": list(HOLD_KEY)}, {"at": RACK_STEPS, "pos": list(HOLD_KEY)}]}}})
        app.say(zone="well", move=HOLD_MOVE, step=0.0)
        settle(READ_EXTRA_S)
        ok, said = hand_is(rows_of(HOLD_KEY))
        check(near(bridge_get("moves.which"), WHICH_HOLD, SAME) and ok and near(bridge_get("moves.p"), 0.0, P_TOL), "the hand takes the key's place, nothing is pulled (%s)" % said)

        print("6  the fingers per key of a move")
        fingers_were = bridge_get("fingers.on")
        bridge_set("fingers.on", 0)      # a finger giving way on the gun would bend the joint this group reads
        try:
            fingers_per_key(app, folder, guns_dir, gun, tracks, settle)
        finally:
            for path, was in g_pose_kept.items():
                put_back(path, was)
            if fingers_were is not None:
                bridge_set("fingers.on", int(fingers_were))

        print("7  the app gone")
        app.say(zone="part", move="rack", step=float(RACK_STEPS))
        settle()
        app.stop()
        time.sleep(STALE_WAIT_S)
        check(near(bridge_get("moves.which"), WHICH_NONE, SAME) and near(bridge_get("slide.back"), 0.0, TOL_U) and near(bridge_get("dock.docked"), NOT_DOCKED, SAME),
              "3 s after the last word: no move, the slide home, the hand let go")
    finally:
        app.stop()
        try:
            os.remove(os.path.join(folder, "evp.json"))
        except OSError:
            pass
        if kept is None:
            try:
                os.remove(tracks_path)
            except OSError:
                pass
        else:
            with open(tracks_path, "wb") as f:
                f.write(kept)
    print("FAILS=%d" % g_fail)
    return 1 if g_fail else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
