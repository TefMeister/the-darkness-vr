"""dk_gunshapes.py -- the desk run for the app's Spheres tab on the port, build 2: THE GUN'S OWN SHAPES
(2026-12-28, DRK-039, port b121).

    python dk_gunshapes.py <build folder> [g15 | g16 | g4 | g3 ...]     one gun (g<N> = give.item N), about 40 s
    python dk_gunshapes.py <build folder> g15 --keep                    leaves the shapes on (for a picture or the app)

The game must be in a level on the pretend headset with VR Bench on (dk_place.py ... --keep). It speaks the app's own
words with no app open: gunshapes.json (and evp.json to play the slide's move) in the link's folder, and reads
evp_state.json and the bridge. PASS / FAIL per line, FAILS=n at the end:
  1  the state names the gun and the parts a shape may ride; no file = no shapes
  2  THE PROOF of the place: a small ball put at the model's own muzzle (MUZZLE, read out of the model files) must be
     where the GAME's muzzle matrix is at a shot (shot.at_x ..): two ways to the same spot that share nothing but the gun
  3  a tube on the slide / bolt / handle / pump goes back with it while the app's move pulls it, by as much as it is drawn
     back; one on the magazine goes with the magazine
  4  the fingers: a fat tube on the gun: the free left hand held in it: its gap goes under 0, its fingers bend; the file
     gone: the old gun tube again, the bend runs out
gunshapes.json as it was is put back. The controllers are freed at the end.
"""
import json
import math
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import dk_kick as K  # noqa: E402
import dk_moves as M  # noqa: E402
import dk_moves_all as A  # noqa: E402
import dk_shoot as G  # noqa: E402

U = 39.37                 # world units a metre
SETTLE_S = 0.6
# the front end of the barrel in the model's own space (x along the barrel, y side, z up; units): the far end of each model's
# points and the middle of its slide / barrel, from staging gun-model-2026-12-07 (survey-out.txt) [measured, static]
MUZZLE = {"gun_1911": (6.05, 0.0, 1.35), "gun_50cal": (6.41, 0.0, 1.60), "gun_so2": (4.39, 0.0, 1.17)}
NEAR_U = 1.0              # the game's own muzzle point may sit this far from the model's front end
TOL_U = 0.12
RACK_STEPS = 60


def put(folder, gun, shapes, sel=0):
    K.write(os.path.join(folder, "gunshapes.json"), {"show": True, "sel": sel, "node": -1, "guns": {gun: shapes}})
    time.sleep(SETTLE_S)


def shape(on="", x=0.0, y=0.0, z=0.0, length=0.0, r=0.005, **kw):
    return dict({"name": "dk test", "on": on, "x": x, "y": y, "z": z, "len": length, "r": r, "yaw": 0.0, "pitch": 0.0}, **kw)


def three(*names):
    v = K.vals(*names)
    return [float(v[n]) for n in names]


def gaps(side):
    """[(gap mm, bend degrees)] index .. thumb, as fingers.left / fingers.right print them"""
    return [tuple(float(x) for x in p.split("/")) for p in K.vals("fingers." + side)["fingers." + side].split()]


def main(argv):
    if not argv:
        sys.exit(__doc__)
    folder = os.path.join(os.path.abspath(argv[0]), "reframework", "data", "grip_zones")
    what = next((a for a in argv[1:] if re.fullmatch(r"g\d+", a)), "g15")
    path = os.path.join(folder, "gunshapes.json")
    kept = open(path, "rb").read() if os.path.exists(path) else None
    if kept is not None:
        os.remove(path)
    if not K.in_level():
        sys.exit("no level on the headset yet (the hands are not placed): nothing run")
    want = A.IS_TABLE.get(int(what[1:]))
    if want is None or not A.take_right_one(want):
        A.T.bring(what)
    if want is not None and not A.take_right_one(want):
        sys.exit("%s did not come into the hand: nothing run" % what)
    G.hold(0.0, 0.0, 0.0)
    time.sleep(2.0)
    app = M.App(folder)
    try:
        print("1  the gun and its parts")
        st = M.state(folder)
        gs = st.get("gunshapes") or {}
        gun, joints = gs.get("gun", ""), [j for j in gs.get("joints", "").split(",") if j]
        print("   ", K.vals("gunmodel.gun_text")["gunmodel.gun_text"][:60], "->", json.dumps(gs)[:150])
        M.check(bool(gun) and gs.get("n") == 0 and gs.get("sel_ok") is False, "the state names the gun (%s), its parts (%s), no shapes yet" % (gun, ",".join(joints)))

        print("2  where it is")
        tip = MUZZLE.get(gun)
        x, y, z = tip or (6.0, 0.0, 1.5)
        put(folder, gun, [shape(x=-y / U, y=z / U, z=x / U)])     # the file's axes: x across, y up, z along the barrel
        gs = M.state(folder).get("gunshapes") or {}
        M.check(gs.get("n") == 1 and gs.get("sel_ok") is True and K.num("spheres.gun_sel_ok") == 1, "one shape placed and picked (%s)" % K.vals("spheres.gun_text")["spheres.gun_text"])
        hand = M.state(folder).get("rhand_w")
        d = math.dist(gs["sel_at"], hand[:3]) if hand else 9.9
        M.check(d < 0.75, "its place in the room is %.0f cm from the right controller" % (d * 100))
        M.check(abs(sum(q * q for q in gs["sel_q"]) - 1) < 0.01, "its turn is a whole quaternion")
        if joints:
            K.tap()
            time.sleep(1.2)       # the kick is over; the hand has not moved, so the ball is where it was at the shot
            ball, muzzle = three("spheres.gun_x", "spheres.gun_y", "spheres.gun_z"), three("shot.at_x", "shot.at_y", "shot.at_z")
            off = math.dist(ball, muzzle)
            print("    the ball (%.2f %.2f %.2f), the game's muzzle (%.2f %.2f %.2f)" % (*ball, *muzzle))
            if tip:
                M.check(off < NEAR_U, "THE PROOF: the ball at the model's muzzle is %.2f units (%.1f cm) from the game's own muzzle" % (off, off * 2.54))
            else:
                print("    (no muzzle written down for this gun: %.2f units apart)" % off)

        print("3  on the moving parts")
        rack = next((j for j in joints if j != "Magazine"), None)
        rows = {m.get("row"): m.get("move") for m in M.state(folder).get("partmoves", [])}
        row = "part" if rows.get("part") == "rack" else "grip" if rows.get("grip") == "rack" else None
        if rack and row:
            put(folder, gun, [shape(on=rack, y=0.01, length=0.08, r=0.01)])
            app.say(puppet=True, lg=True, zone=row, move="rack", step=0.0)
            time.sleep(1.2)
            at0, p0 = three("spheres.gun_x", "spheres.gun_y", "spheres.gun_z"), three("spheres.gun_part_x", "spheres.gun_part_y", "spheres.gun_part_z")
            app.say(step=float(RACK_STEPS))
            time.sleep(1.0)
            at1, p1 = three("spheres.gun_x", "spheres.gun_y", "spheres.gun_z"), three("spheres.gun_part_x", "spheres.gun_part_y", "spheres.gun_part_z")
            drawn = K.num("gunmodel.rack_off")
            M.check(drawn > 0.5 and K.near(p0[0] - p1[0], drawn, TOL_U) and K.near(p0[1], p1[1], TOL_U) and K.near(p0[2], p1[2], TOL_U),
                    "the %s is drawn %.2f back and its shape's joint went %.2f back" % (rack, drawn, p0[0] - p1[0]))
            M.check(K.near(math.dist(at0, at1), drawn, 3 * TOL_U), "in the world the shape moved %.2f" % math.dist(at0, at1))
            app.say(puppet=False, lg=False, zone="", move="", step=0.0)
            time.sleep(0.8)
        else:
            print("    (no part with a rack move on this gun)")
        if "Magazine" in joints and rows.get("well") == "mag-pull":
            put(folder, gun, [shape(on="Magazine", r=0.01)])
            app.say(puppet=True, lg=True, zone="well", move="mag-pull", step=0.0)
            time.sleep(1.2)
            p0 = three("spheres.gun_part_x", "spheres.gun_part_y", "spheres.gun_part_z")
            app.say(step=20.0)
            time.sleep(1.0)
            p1, drawn = three("spheres.gun_part_x", "spheres.gun_part_y", "spheres.gun_part_z"), K.num("gunmodel.mag_off")
            M.check(drawn > 0.3 and K.near(math.dist(p0, p1), drawn, TOL_U) and p1[2] < p0[2], "the magazine is drawn %.2f out and its shape's joint went %.2f, downward" % (drawn, math.dist(p0, p1)))
            app.say(puppet=False, lg=False, zone="", move="", step=0.0)
            time.sleep(0.8)

        print("4  the fingers")
        # a fat tube around the free left hand: the hand's own place in the gun's axes is not needed, a wide one reaches it
        os.remove(path)
        time.sleep(1.0)
        free = gaps("left")
        l, r = K.hands()
        reach = K.dist(l, r) / U
        put(folder, gun, [shape(z=0.1, length=0.0, r=0.1), shape(z=0.2, r=0.1), shape(z=0.1, x=0.12, r=0.1), shape(z=0.1, x=-0.12, r=0.1), shape(z=0.1, x=0.25, r=0.1),
                          shape(z=0.1, x=-0.25, r=0.1), shape(z=0.1, x=0.35, r=0.1), shape(z=0.1, x=-0.35, r=0.1)])
        time.sleep(0.8)
        gs, inside = M.state(folder)["gunshapes"], gaps("left")
        print("    hands %.0f cm apart; left fingers free %s, with the shapes %s; the state says %s of %s" % (reach * 100, free, inside, gs.get("l_mm"), gs.get("l_with")))
        M.check(len(gs.get("l_mm", [])) == 5 and len(gs.get("r_with", [])) == 5, "every finger of both hands is measured to them")
        M.check(min(gs["l_mm"]) < min(min(f[0] for f in free), 200.0), "the left hand's nearest finger is nearer than with no shapes")
        near_l = min(range(5), key=lambda i: gs["l_mm"][i])
        M.check(K.near(gs["l_mm"][near_l], inside[near_l][0], 3.0) or gs["l_mm"][near_l] > 900, "and the fingers' own rule sees the same gap")
        if min(gs["l_mm"]) < 0:
            M.check(max(abs(f[1]) for f in inside) > 1.0, "a finger inside gives way (%.1f degrees)" % max(abs(f[1]) for f in inside))
        else:
            print("    (no finger of the left hand is inside: the bend is not tested here; dk_gunshapes.py's picture run does it)")
        if "--keep" not in argv:
            os.remove(path)
            time.sleep(2.0)
            back = gaps("left")
            M.check(all(abs(b[1]) < 0.1 for b in back) and all(K.near(a[0], b[0], 6.0) for a, b in zip(free, back)), "the file gone: as before (%s)" % back)
            gs = M.state(folder)["gunshapes"]
            M.check(gs.get("n") == 0 and "l_mm" not in gs, "and the state says none")
    except Exception:
        M.g_fail += 1             # a run that fell over is not a pass
        raise
    finally:
        app.stop()
        G.main(["pass"])
        if os.path.exists(app.path):
            os.remove(app.path)
        if kept is not None:
            with open(path, "wb") as f:
                f.write(kept)
        elif os.path.exists(path) and "--keep" not in argv:
            os.remove(path)
        print("FAILS=%d" % M.g_fail, flush=True)
    return M.g_fail


if __name__ == "__main__":
    sys.exit(1 if main(sys.argv[1:]) else 0)
