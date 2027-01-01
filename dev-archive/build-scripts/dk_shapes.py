"""dk_shapes.py -- the desk run of ZONES SHAPED WITH NODES and THE GRIP ANIMATION ZONE on the port (2027-01-01, DRK-039,
Enhanced VR Presence step E, port b156).

    python dk_shapes.py <build folder>        the whole check, PASS / FAIL per line, FAILS=n at the end, about 2 minutes

The game must be in a level on the pretend headset with VR Bench on and a magazine pistol in the right hand
(dk_place.py ... --keep, then dk_evp_gun.py 1 40), and NO robot hands running (no puppet.py: this script holds both
controllers itself, as dk_parts.py does). It speaks the app's own words with no app open (zones.json, tracks.json,
evp.json in the link's folder) and reads evp_state.json and the bridge.
  1  what the port says with no nodes anywhere: each row's six keys (nodes, anim, at, onpart, spot, side); a left hand
     away from the gun is the spot "free"
  2  A ROW WITH NO NODES, AS BEFORE: the slide's row 2 cm big: a hand in its middle docks with LG, a hand 7 cm along the
     barrel does not
  3  NODES: the same row with two linked nodes 16 cm apart along the barrel, 2 cm thick: the row's own place does not move
     (a node's x y z are not the row's), the hand 7 cm along the barrel DOCKS, a hand 7 cm to the side does not
  4  THE GRIP ANIMATION ZONE: a 10 cm zone about the slide's own place: a free hand 7 / 5 / 0 cm from it is 0.3 / 0.5 / 1
     deep, docked on nothing, still "free" (the row has no approach yet); then with a "near-part" move in tracks.json the
     drawn hand is shifted by the key at that depth and the spot is "ready at <spot>"
  5  THE APP'S HAND APPROACH (evp.json "move": "near-part", "near_dir"): frame 0 / 30 / 60 = on the zone's edge, half way,
     in the middle, from the gun's left and from ahead; with no animation zone the walk is in the grip zone's nodes
  6  everything taken away again: the plain sphere, no animation zone; the app gone: the hand is let go
zones.json and tracks.json as they were are put back at the end, and the controllers are freed.
"""
import json
import math
import os
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_moves as M  # noqa: E402

VB = os.path.expanduser("~/github-backups/_lanes-next-wt/plugins/lanes/tools/vrbench")
sys.path.insert(0, VB)
import vb_input as I  # noqa: E402
import vb_settings as S  # noqa: E402

U = 39.37                       # world units a metre
HEAD_Y_M = 1.7
RIGHT = (0.15, HEAD_Y_M - 0.12, -0.38)   # dk_parts.py's hold of the right hand
PITCH_DEG = 60.0
REWRITE_S = 0.05
SETTLE_S = 1.0                  # several polls (50 ms), hand solves, and a state write (250 ms)
FILE_S = 0.6                    # after zones.json / tracks.json changed: the link's next read
AWAY = (-8.0, 0.0, -10.0)       # the left hand clear of every zone (rows right, back, up from the right controller)
ROW_R_M = 0.02                  # the slide's row for this test: 2 cm
TUBE_HALF_M = 0.08              # its nodes: 8 cm ahead of and behind its middle
ANIM_R_M = 0.10                 # its animation zone
ALONG_M = 0.07                  # the hand 7 cm along the barrel / to the side
NEAR_UP_M = 0.02                # the approach's last key: the hand 2 cm up
NEAR_STEPS = 60
TOL_DEPTH = 0.03
TOL_U = 0.08                    # world units (2 mm)
SAME = 0.1
ZONE_PART = 1
BY_APP, BY_HAND = 1, 2
LOOK_S = 0.15                   # between two looks while waiting for a value
LET_GO_S = 0.4                  # the hand taken away: the dock lets go
AWAY_S = 0.5                    # ... and before the app's hand takes over
KEYS_EXTRA_S = 0.5              # after tracks.json changed: one more poll, and the pose picker's look
DIST_TOL_U = 0.3                # a distance the bridge says (the pretend hand's own wobble)
TINY_U = 0.01                   # "nothing" in world units, and in a depth
BACK_TOL_U = 0.02               # the slide at rest
HALF_IN_M = 0.05                # half way into the 10 cm animation zone
OUT_M = 0.12                    # outside it
EDGE_M = 0.0999                 # on its edge, just inside
MID_OFF_M = 0.01                # a hand a centimetre off a row's middle
DEPTHS = ((7, 0.3), (5, 0.5), (0, 1.0))   # centimetres from the part's place -> the depth wanted
HALF_STEP, LAST_STEP = 30.0, 60.0         # the approach's slider half way and at its end


def axes():
    p = math.radians(PITCH_DEG)
    return (1.0, 0.0, 0.0), (0.0, math.cos(p), math.sin(p)), (0.0, math.sin(p), -math.cos(p))


class Hands(threading.Thread):
    """both controllers held: the right one still, the left at a spot along the right one's rows (world units)"""

    def __init__(self):
        super().__init__(daemon=True)
        self.lock = threading.Lock()
        self.local, self.squeeze, self.on = AWAY, 0.0, True

    def put(self, local, squeeze=0.0):
        with self.lock:
            self.local, self.squeeze = tuple(local), squeeze

    def run(self):
        x, y, f = axes()
        pr = I.pose_from_ypr(RIGHT, 0.0, PITCH_DEG)
        while self.on:
            with self.lock:
                local, squeeze = self.local, self.squeeze
            at = tuple(RIGHT[i] + (local[0] * x[i] + local[1] * y[i] + local[2] * f[i]) / U for i in range(3))
            pl = I.pose_from_ypr(at, 0.0, PITCH_DEG)
            inp = I.Input().mode(poses="set", buttons="set")
            inp.hand(S.HAND_RIGHT, grip=pr, aim=pr)
            inp.hand(S.HAND_LEFT, grip=pl, aim=pl, squeeze=squeeze, trigger=0.0)
            I.write(inp)
            time.sleep(REWRITE_S)

    def stop(self):
        self.on = False
        self.join(1.0)
        I.write(I.Input().mode(poses="pass", buttons="pass"))


def rows(left_m=0.0, up_m=0.0, fwd_m=0.0):
    """a place in the file's axes (metres: left, up, forward) as the port's rows right, back, up (world units)"""
    return (-left_m * U, -fwd_m * U, up_m * U)


def add(a, b):
    return tuple(a[i] + b[i] for i in range(3))


def get(name):
    return M.bridge_get(name)


def zone_of(st, row):
    for z in st.get("zones", []):
        if z.get("id") == row:
            return z
    return {}


def until(fn, wait=4.0):
    end = time.time() + wait
    while True:
        v = fn()
        if v or time.time() >= end:
            return v
        time.sleep(LOOK_S)


def main(argv):
    if not argv:
        sys.exit(__doc__)
    folder = os.path.join(os.path.abspath(argv[0]), "reframework", "data", "grip_zones")
    zones_path, tracks_path = os.path.join(folder, "zones.json"), os.path.join(folder, "tracks.json")
    gun = get("gun.model_a")
    if not gun:
        sys.exit("no gun in the right hand (gun.model_a 0, or the bridge does not answer): nothing run")
    gun = str(int(gun))
    if get("shape.part_nodes") is None:
        sys.exit("this build has no shape.* readouts: it takes no nodes (older than b156): nothing run")
    kept = {}
    for p in (zones_path, tracks_path):
        kept[p] = open(p, "rb").read() if os.path.exists(p) else None
    base = json.loads(kept[zones_path].decode("utf-8")) if kept[zones_path] else {}
    check = M.check

    def write(path, d):
        with open(path + ".new", "w") as f:
            json.dump(d, f)
        os.replace(path + ".new", path)
        time.sleep(FILE_S)

    def zones(part_row):
        d = json.loads(json.dumps(base))
        own = d.setdefault(gun, {})
        if part_row is None:
            own.pop("part", None)
        else:
            own["part"] = part_row
        write(zones_path, d)

    def part_mid():
        return tuple(get("guns.part_" + k) for k in ("x", "y", "z"))

    hands = Hands()
    hands.start()
    app = M.App(folder)
    try:
        zones(None)
        write(tracks_path, {})
        hands.put(AWAY)
        time.sleep(SETTLE_S)

        print("1  what the port says with no nodes anywhere")
        st = M.state(folder)
        part, well = zone_of(st, "part"), zone_of(st, "well")
        spot = part.get("spot", "")
        print("     gun %s (%s): the slide's row is the spot '%s', at %s from its part; r %.3f m" % (gun, st.get("gunname"), spot, part.get("at"), part.get("r", 0)))
        check(part.get("nodes") == 1 and part.get("anim") is False and isinstance(part.get("at"), list) and len(part["at"]) == 3 and part.get("side") == "l" and spot != "",
              "the slide's row says one node, no animation zone, where it stands, its spot word and its hand (%s)" % {k: part.get(k) for k in ("nodes", "anim", "at", "onpart", "spot", "side")})
        check(part.get("onpart") is True and well.get("onpart") is False and well.get("nodes") == 1, "the slide's row rides its part, the magazine's row does not")
        check(M.near(get("shape.part_nodes"), 1, SAME) and M.near(get("shape.anim"), 0, SAME), "the bridge: one node, no animation zone")
        check(st.get("lspot") == "free" and M.near(get("near.zone"), -1, SAME), "a left hand away from the gun is the spot 'free', coming onto no row (lspot '%s')" % st.get("lspot"))

        print("2  a row with no nodes, as before")
        zones({"r": ROW_R_M})
        mid0 = part_mid()
        check(all(v is not None for v in mid0), "the slide's row as used: %s" % (mid0,))
        hands.put(mid0, 1.0)
        check(until(lambda: M.near(get("dock.zone"), ZONE_PART, SAME)), "a hand in the row's middle with LG: docked on the slide (dock.zone %s)" % get("dock.zone"))
        check(until(lambda: M.state(folder).get("lspot") == spot), "... and its spot is '%s'" % spot)   # the pose picker looks five times a second
        hands.put(AWAY)
        until(lambda: M.near(get("dock.zone"), -1, SAME))
        along = add(mid0, rows(fwd_m=ALONG_M))
        hands.put(along, 1.0)
        time.sleep(SETTLE_S)
        check(M.near(get("dock.zone"), -1, SAME) and M.near(get("slide.dist"), ALONG_M * U, DIST_TOL_U),
              "a hand 7 cm along the barrel with LG: NOT docked, the 2 cm reach does not get there (dock.zone %s, %.2f units from the middle)" % (get("dock.zone"), get("slide.dist") or -1))
        hands.put(AWAY)
        time.sleep(LET_GO_S)

        print("3  the same row with two linked nodes along the barrel")
        tube = {"r": ROW_R_M, "nodes": [{"x": 0, "y": 0, "z": -TUBE_HALF_M, "r": ROW_R_M}, {"x": 0, "y": 0, "z": TUBE_HALF_M, "r": ROW_R_M}], "links": [[0, 1]]}
        zones(tube)
        check(until(lambda: M.near(get("shape.part_nodes"), 2, SAME)) and zone_of(M.state(folder), "part").get("nodes") == 2, "the port took both nodes (the bridge and the state file)")
        mid = part_mid()
        check(all(M.near(a, b, TINY_U) for a, b in zip(mid, mid0)), "the row's own place did not move: a node's x y z are not the row's (%s)" % (mid,))
        asks = get("shape.asks") or 0
        hands.put(along, 1.0)
        check(until(lambda: M.near(get("dock.zone"), ZONE_PART, SAME)), "the hand 7 cm along the barrel with LG: DOCKED on the slide now (dock.zone %s)" % get("dock.zone"))
        check((get("shape.asks") or 0) > asks, "the row's shape was asked (shape.asks %s -> %s)" % (asks, get("shape.asks")))
        hands.put(AWAY)
        until(lambda: M.near(get("dock.zone"), -1, SAME))
        hands.put(add(mid0, rows(left_m=ALONG_M)), 1.0)
        time.sleep(SETTLE_S)
        check(M.near(get("dock.zone"), -1, SAME), "a hand 7 cm to the gun's left with LG: not docked, it is outside the tube")
        hands.put(AWAY)
        time.sleep(LET_GO_S)

        print("4  the grip animation zone, a free hand")
        tube_anim = dict(tube, anim=[{"x": 0, "y": 0, "z": 0, "r": ANIM_R_M}], anim_links=[])
        zones(tube_anim)
        st = until(lambda: (lambda s: s if zone_of(s, "part").get("anim") else None)(M.state(folder)))
        check(bool(st) and M.near(get("shape.anim"), 1 << ZONE_PART, SAME), "the port took the animation zone (the state file and the bridge)")
        at = zone_of(st or {}, "part").get("at") or [0, 0, 0]
        pmid = add(mid0, rows(-at[0], -at[1], -at[2]))   # the PART's own place: the row's, less where the row stands on it
        for cm, want in DEPTHS:
            hands.put(add(pmid, rows(left_m=cm / 100.0)), 0.0)
            time.sleep(SETTLE_S)
            d = get("near.depth")
            check(M.near(get("near.zone"), ZONE_PART, SAME) and M.near(get("near.by"), BY_HAND, SAME) and M.near(d, want, TOL_DEPTH) and M.near(get("dock.zone"), -1, SAME),
                  "a free hand %d cm beside the slide's place: coming onto the slide, %.2f deep (wanted %.1f), docked on nothing" % (cm, d if d is not None else -1, want))
        hands.put(add(pmid, rows(left_m=HALF_IN_M)), 0.0)
        time.sleep(SETTLE_S)
        check(M.near(get("near.keyed"), 0, SAME) and M.state(folder).get("lspot") == "free" and all(M.near(get("near.off_" + k), 0.0, TINY_U) for k in ("right", "back", "up")),
              "the row has no approach yet: nothing moves the hand, its spot stays 'free'")
        hands.put(add(pmid, rows(left_m=OUT_M)), 0.0)
        time.sleep(SETTLE_S)
        check(M.near(get("near.zone"), -1, SAME), "12 cm out: coming onto no row")
        write(tracks_path, {gun: {"near-part": {"steps": NEAR_STEPS, "keys": [{"at": 0, "pos": [0, 0, 0], "rot": [0, 0, 0]}, {"at": NEAR_STEPS, "pos": [0, NEAR_UP_M, 0], "rot": [0, 0, 0]}]}}})
        hands.put(add(pmid, rows(left_m=HALF_IN_M)), 0.0)
        time.sleep(SETTLE_S + KEYS_EXTRA_S)
        up = get("near.off_up")
        check(M.near(get("near.keyed"), 1, SAME) and M.near(up, NEAR_UP_M * U / 2, TOL_U) and M.near(get("near.off_right"), 0.0, TOL_U),
              "with a near-part move: half way in, the drawn hand is shifted half the last key's 2 cm up (%.2f units, wanted %.2f)" % (up if up is not None else -1, NEAR_UP_M * U / 2))
        st = M.state(folder)
        check(st.get("lspot") == "ready at " + spot, "... and its spot is 'ready at %s' (lspot '%s')" % (spot, st.get("lspot")))
        hands.put(add(pmid, rows(left_m=EDGE_M)), 0.0)
        time.sleep(SETTLE_S)
        check(M.near(get("near.off_up"), 0.0, TOL_U), "at the zone's edge the shift is nothing: crossing the edge never jumps (%.3f units)" % (get("near.off_up") or 0))
        hands.put(AWAY)
        time.sleep(AWAY_S)

        print("5  the app's HAND APPROACH")
        edge_u = ANIM_R_M * U
        for step, right, upw in ((0.0, -edge_u, 0.0), (HALF_STEP, -edge_u / 2, NEAR_UP_M * U / 2), (LAST_STEP, 0.0, NEAR_UP_M * U)):
            app.say(puppet=True, lg=False, zone="part", move="near-part", step=step, near_dir=[1, 0, 0])
            time.sleep(SETTLE_S)
            got = tuple(get("near.off_" + k) for k in ("right", "back", "up"))
            check(M.near(get("near.by"), BY_APP, SAME) and M.near(get("near.zone"), ZONE_PART, SAME) and M.near(get("near.depth"), step / NEAR_STEPS, TINY_U) and
                  M.near(got[0], right, TOL_U) and M.near(got[1], 0.0, TOL_U) and M.near(got[2], upw, TOL_U),
                  "frame %d from the gun's left: the hand %.2f right, %.2f back, %.2f up of the zone's middle (wanted %.2f, 0, %.2f)" % (step, got[0] or 0, got[1] or 0, got[2] or 0, right, upw))
        st = M.state(folder)
        check(st.get("puppet") is True and st.get("zone") == "part" and st.get("move") == "near-part" and st.get("lspot") == "ready at " + spot and st.get("part", {}).get("ok") is False,
              "the state file: the app's hand on the slide's row, the move near-part, the spot 'ready at %s', no part pulled (%s)" % (spot, {k: st.get(k) for k in ("puppet", "zone", "move", "lspot")}))
        check(M.near(get("dock.zone"), -1, SAME) and M.near(get("slide.back"), 0.0, BACK_TOL_U), "the hand is not docked and the slide is not pulled")
        app.say(step=0.0, near_dir=[0, 0, 1])
        time.sleep(SETTLE_S)
        check(M.near(get("near.off_back"), -edge_u, TOL_U) and M.near(get("near.off_right"), 0.0, TOL_U), "frame 0 from ahead: on the edge, 10 cm ahead along the barrel (%.2f back)" % (get("near.off_back") or 0))
        zones(tube)   # no animation zone: the walk is in the grip zone's own nodes, about the row's middle
        time.sleep(SETTLE_S)
        check(M.near(get("near.off_back"), -(TUBE_HALF_M + ROW_R_M) * U, TOL_U), "no animation zone: frame 0 from ahead is the tube's end cap, 10 cm ahead of the row's middle (%.2f back)" % (get("near.off_back") or 0))
        app.say(near_dir=[1, 0, 0])
        time.sleep(SETTLE_S)
        check(M.near(get("near.off_right"), -ROW_R_M * U, TOL_U), "... and from the gun's left the tube's side, 2 cm (%.2f right)" % (get("near.off_right") or 0))
        app.say(puppet=False, lg=False, zone="", move="", step=0.0)
        time.sleep(SETTLE_S)
        check(M.near(get("near.by"), 0, SAME), "the app lets go: nobody's hand is coming onto a row")

        print("6  everything taken away again")
        zones(None)
        write(tracks_path, {})
        st = until(lambda: (lambda s: s if zone_of(s, "part").get("nodes") == 1 and zone_of(s, "part").get("anim") is False else None)(M.state(folder)))
        check(bool(st) and M.near(get("shape.part_nodes"), 1, SAME) and M.near(get("shape.anim"), 0, SAME), "the row is the plain sphere again, with no animation zone")
        hands.put(add(part_mid(), rows(left_m=MID_OFF_M)), 1.0)
        check(until(lambda: M.near(get("dock.zone"), ZONE_PART, SAME)), "... and docks a hand in its middle as it always did")
        hands.put(AWAY)
        until(lambda: M.near(get("dock.zone"), -1, SAME))
    finally:
        app.stop()
        for p, was in kept.items():
            M.put_back(p, was)
        hands.stop()
    print("FAILS=%d" % M.g_fail)
    return 1 if M.g_fail else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
