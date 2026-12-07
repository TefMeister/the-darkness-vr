# Every gun gets its own grip zones, on its own model (port b077, 2026-12-07, ordinary session, Opus)

`[ID DRK-027]` (with `[ID DRK-024]` two hands on long guns, `[ID DRK-015]` the guns' moving parts). Tefa: *"can you work
through The Darkness weapons and two handing, and adding grip zones to every gun? again taking inspiration from re8"*.

## 1. Every campaign gun's model, read `[measured 2026-12-07, static]`

`staging/the-darkness-vr/gun-model-2026-12-07/`: `survey.py` (each gun's skeleton and, per bone, the box of its points;
the pieces of a model merged from every archive that holds one) and `slices.py` (a gun's outline along its barrel). Both
read only; the pistol's numbers come out as on 2026-12-02. Output: `survey-out.txt`.

New file-format fact: the vertex-buffer head (`VERTEXFRAMES`) is **52 bytes on some models and 56 on others**
(shg_combat, smg, gun_so2, the revolvers, ww1_rifle_01); on the 56-byte ones the box sits 4 bytes later. The point
count is safest taken from the bone table (`BONEDEFORM`'s first word). On the 56-byte models the bone numbers in the
bone table are not the skeleton's own (gun_so2: table bone 0 = the slide, whose pivot is skeleton bone 2); the boxes
are right, which bone moves which part there is for the parts job.

| model | what it is | bones | the parts, from their shape (model space: x along the barrel, z up, world units) |
| --- | --- | --- | --- |
| gun_1911 | the pistol | 5 | slide, hammer, magazine (2026-12-02) |
| gun_50cal | the .50 pistol | 5 | slide (x -1.5..5.1), hammer, magazine (down to z -3.1) |
| gun_so2 | the SO2 pistol | 4 | slide (x -1.2..4.3), magazine (down to z -2.7) |
| gun_revolver_01/02/03 | revolvers | 14 | the cylinder (x 2.7..3.9), its six chambers, hammer, trigger |
| gun_mauser_01 | the Mauser pistol | 4 | a bolt on top (x -0.2..3.9), hammer; the magazine is fixed |
| smg | the SMG | 4 | the magazine inside the grip (down to z -6.4), a bolt on top with its knob to the side, something under the front (x 2.3..4.3, to z -2.5): a front grip |
| shg_combat | the combat shotgun | 5 | **the pump** on the tube (x 9.3..17.9, z -0.2..2.2), a loading port under the receiver |
| shg_riot | the riot shotgun (64 rounds) | 3 | **a drum** under the receiver (x 2.2..5.7, as wide as the gun), a small side handle; the fore-end x 9..17 |
| ass_automatic | the assault rifle | 4 | **the magazine** (x 3.4..8.0, to z -5.1), a cocking handle on one side; the fore-end x 9.2..15 |
| ass_tactical | the tactical rifle | 4 | the magazine (x 2.6..4.7), a handle on top at the back; the fore-end x 9..12 |
| ww1_rifle_01 | the Otherworld rifle | 3 | **the bolt** with its handle to one side (x 0.3..5.5); the fore-end x 9..17 |
| gun_darkness_01/02, gatlin_gunner, ww1_machinegun_02 | the Darkness guns, the minigun, a mounted gun | | not in the table yet: they keep the old zones |

The origin of every model is the top of the pistol grip (the handle hangs below it, the barrel runs ahead).

## 2. What RE8 does, and what was taken over

Village's zones ride the GUN (a sphere round one of its parts), not a spot in the air beside the right hand; each gun has
only the zones it has parts for (Tefa 2026-10-30: "fewer zones per gun"); long guns have a front grip; on a pump shotgun
the pump IS the front grip (2026-11-01); revolvers a grip handle and no magazine; zones.json can switch any zone on or
off per gun (`"on"`). All of these are in port b077. **Not taken over:** Village's magazine pistols have no front grip at
all (Tefa 2026-10-30: the left hand holds the magazine instead). The Darkness pistol keeps the front grip Tefa wore on
b050 / b055; that is Tefa's call (asked).

## 3. Port b077 = b076 + every gun its own zones

- `vr_gun_table.h/.cpp` (new, pure logic): the table above, each gun told apart by its bone count and two pivots, its
  kind, its three zones (front grip / part / well) in model space with their reach and a label ("pump", "bolt",
  "magazine", ...), which of them are **live** (take the hand now), and a long gun's fore-end range. The pistols
  (1911, .50, SO2) keep Tefa's worn spots around the right hand, all live as before; the revolvers and the Mauser a grip
  handle only (no slide, no well); the SMG, the shotguns and the rifles have their zones on their models, **the front
  grip live** (the pump on the combat shotgun), the rest placed but not live yet (their jobs, a pump stroke, a bolt, a
  rifle magazine, come gun by gun as on Village).
- **Where the model sits in the hand, learned live**: the draw hook (`vr_gun_model.cpp`, `sub_821D3DA0`) now names the
  gun of every right-hand draw and, from the game's item matrix and the right controller the hand solve placed the gun
  from, learns where the model sits in the controller's axes (averaged; only while the controller is still). A place
  that does not fit a gun in the hand (origin over 35 cm away, barrel pointing back, a scaled matrix) is not used.
- `vr_one_gun.cpp`: the dock takes the gun's zones from the table (a zone the gun lacks neither shows nor takes the hand;
  a non-live one shows but does not take it); a long gun's fore-end range comes from its model; the two-hand aim uses the
  gun's own front grip height and side. A gun not in the table, or with no sane place yet: exactly as before.
  `guns.on` (`DK_VR_GUN_ZONES`, default 1) switches it all off.
- `vr_zones_link.cpp`: a gun placed on its model takes only its OWN zones.json entry ("default" holds the pistol's
  spots); `"on": false` per zone, per gun or for all (RE8's switch); zones_state.json lists only the zones the gun has,
  with their labels and the gun's name. Enhanced VR Presence's state lists only those too.
- Bridge: `gunmodel.gun`, `gunmodel.rel_n`, `gunmodel.gun_text`, `guns.on`, `guns.gun`, `guns.placed`, `guns.grip_x/_y/_z`.
- Tests `tests/gun_table` 23 of 23 `[verified-numerically 2026-12-07]`; the port compiles and links
  `[compile-verified 2026-12-07]`. Test copy `C:\NonSteam\the-darkness\build-test-b077` (b076 + this); **not installed**:
  the headset icon still starts b075.

## 4. The run (2026-12-07 19:00-19:15, pretend headset, NY3_Mansion, session alone)

`[verified-live 2026-12-07, simulator, n=1 run]`. Log kept: `%TEMP%\dk-b077\b077-run1.log` (game content off GitHub).

- `give.item 1` + `holster.want 21`: `[GUNS] in the drawn right hand: the combat shotgun, a pump shotgun` (told apart by
  its skeleton, the first time), and `its origin -0.17 right -0.61 back -2.53 up of the right grip, barrel along back
  -0.93, scale 1.00: its zones ride on it`. `guns.placed` 1, `two.long` 1.
- Held still, the pump zone sat at `right 5.43, back (slides), up -5.29` from the right controller, steady to 0.05 units
  over 6 s. **That is 14 cm right and 13 cm below the controller's barrel line**: either the game draws the shotgun that
  far off the controller's line, or the learned place is wrong. Not settled (below).
- The first reading after the right hand jumped to a new pose was off (`up -0.30`): the drawn hand trails the
  controller (the IK blend), and the stillness test looks at the controller only. Settles within about a second.
- **The dock on the new pump zone was not tried:** partway through, the pretend hands stopped following `dk_two.py`
  (the left-to-right distance stayed 15.72 units whatever was asked; a 90-second background hold started earlier may
  still have been writing). FAULTS.md row. The game was closed by its own quit, VR Bench off.

## 5. Not established

- Whether the drawn shotgun really sits 14 cm right / 13 cm below the controller's barrel line (a side picture with the
  Enhanced VR Presence fly camera, "Look at the gun", or the full learned place in the log), and so whether the pump
  zone is ON the drawn pump.
- That the left hand docks on the pump zone and the two-hand aim follows on it.
- Every other gun's recognition (the table's pivots are the files'; the 1911's matched the running game to 0.01 on
  2026-12-02) and its place in the hand.
- How it feels (Tefa).

## 6. Port b078: the magazine pistols the Village way (2026-12-07 19:5x)

Tefa, asked whether the pistol keeps its front grip or goes Village's way: *"switch to village way please"*. In
`vr_gun_table.cpp` the 1911, the .50 and the SO2 have no front grip any more; their "well" zone (labelled "magazine")
is the left hand's hold: it catches an empty hand while the gun holds its magazine (DRK-025's rule), takes a magazine in
as before, and B with the hand there still catches the magazine in the palm. The revolvers and the Mauser keep their grip
handle (Village: revolvers have no magazine to hold). Tests 23 of 23, compiled; test copy `build-test-b078`, not run,
not installed. Where the hand sits on the magazine is the well's old spot (the bottom of the handle, a first guess on
2026-11-30): for the Grip Zones window once it is worn.

## 7. The b078 run, and port b081: every gun its own hand pose, the barrel along the controller (2026-12-07 19:2x-19:5x, session alone, Opus)

Pretend headset (OpenXR Simulator + VR Bench), NY3_Mansion, `dk_place.py --keep`. Logs kept at `%TEMP%\dk-b079`,
`dk-b080`, `dk-b081` (game content, off GitHub). Port b079 = b078 + `gunmodel.gun_text` with the whole learned place
(all nine axis numbers, the origin, the sample count; refreshed every 30 samples).

**Step 1, is the shotgun really there? Yes, and the reason is the hand, not the shotgun** `[verified-live 2026-12-07,
simulator, n=1 run, 8 weapon numbers]`. The learned place is steady (thousands of samples, axes unit length and square)
and the same shape for every gun: the barrel (model +x) points **28 degrees right** of the controller's barrel line for
the pistol (1911) and the SMG (`0.47 right -0.88 back 0.00 up`), **34-35 degrees right** for both shotguns and both
rifles (`0.56 -0.83 0.00`), and every gun is rolled (its up `-0.50 / -0.62` toward the right). So the pump zone sat ON
the drawn pump (14 cm right of the line because the whole gun is turned). Why: the hand poser's gun slots 1-8 hold no
pose of their own (`pose.text` "saved: left no right no"), so every gun is held with the EMPTY HANDS' pose (slot 0),
and the game holds a gun with the wrist turned. This fits Tefa's "hands and guns aim a little to the right"
(2026-11-28) and the pistol's front grip worn "3 cm too much to left" (2026-11-30: 6.5 cm ahead at 28 degrees is 3 cm).
Also seen: right after a give the game holds a long gun differently (21 degrees, not 34) until it is put away and drawn
again.

**Step 2** (combat shotgun, `dk_two.py 5.41 -12 -5.35 8`, foreground): `[DOCK] the left hand docked on grip`, `dock.zone`
0, `[TWO] the long gun is now aimed by both hands (item #21)`, `two.active` 1. Pass.

**Step 3** (`give.set 2`, then `dk_gun_places.py`, a new tool): told apart and placed (`guns.placed` 1): the combat
shotgun, the riot shotgun, the assault rifle, the tactical rifle, the SMG; the 1911 (hand-space zones, `guns.placed`
0 as built). Weapon numbers 9 and 10 draw the assault rifle's model too (`gun.model_a` 1021 for 13, 9, 10). **Not
reached:** the revolver, the .50, the SO2, the Mauser, the WW1 rifle: `holster.want 1` always brings the 1911 (all the
pistols share number 1), and no other number drew the WW1 rifle.

**Step 4** (the 1911, Village's way): LG at the old front grip spot: no dock (`dock.zone` -1, `two.active` 0); LG on the
magazine: `[DOCK] docked on well`, `dock.zone` 2; B there (`dk_two.py ... --b`, new): `[EJECT] ... caught in the palm`,
`reload.own` 1; pushed back up: `the gun's own magazine pushed back in`. Pass.

**Port b080 / b081: each gun its own right-hand pose** (`vr_gun_lineup.cpp` new, `dkgt::LineUp` in `vr_gun_table.cpp`,
`vr_hand_pose.cpp`). The hand's rows are O x C and the gun's are A x hand, so the learned place is A x O; the pose
O' = O x rot x kAligned = A^T x kAligned lays the barrel along the controller's line, upright (Village's way), and is
the same whatever slot 0 holds. Taken by itself the first time a gun has been held for 300 samples (about 2 s), kept in
`dk_gun_lineup.txt` beside the game (one line per gun), used from the first frame at later launches. A slot Tefa lines
up by hand in the poser keeps his pose. `guns.lineup` (`DK_VR_GUN_LINEUP`, default 1; 2 = not the pistols; 0 = off),
`guns.lineup_redo` (take the held gun's again), `guns.lineup_text`. Tests `tests/gun_table` 26/26
`[verified-numerically 2026-12-07]`. b080 missed three guns: the held-gun word that picks the pose slot read 0 (empty
hands) with the riot shotgun, the tactical rifle and the SMG in hand; b081 counts slot 0 as "no gun pose".
- b081 run `[verified-live 2026-12-07, simulator, n=1 run]`: every gun reached reads `barrel x -> 0.00 -1.00 0.00, up z
  -> 0.00 0.00 1.00` (the 1911, the SMG, both shotguns, both rifles). The riot shotgun was first taken in the give's hold
  (0.19 right after); `guns.lineup_redo` with it held took it again: along the line.
- With the shotgun straight, its pump zone sits 4 cm left, 29 cm ahead and 9 cm below the right controller (was 14 cm
  right, 13 cm below).
- **Installed:** `build-home-xr-b081` (the Desktop icon picks it; b075's headset script with `DK_GIVE=long`, Tefa's
  hand poses kept, `dk_gun_lineup.txt` with the six guns). Saved build `gun zones/v0.1.0-b068`.

**Not established (for the wear):**
- How it looks and feels: the guns now point where the hand points, so Jackie's hand is turned against the empty
  hands' pose (Tefa can fine-tune a gun's slot in the poser; that pose then wins).
- **Where the long guns sit along the hand:** the shotgun's and the rifles' grip top (the model's origin) is about 12 cm
  BELOW the right controller, the pistol's 3.5 cm above. Whether the drawn right hand is on the long gun's grip, or the
  gun hangs below it, needs eyes: in-game pictures of the hands came out as sleeves (the bridge's `shot` does show the
  game's frame, both eyes; the head turn did not reach it).
- The give's hold (21 degrees): whether a gun picked up in the world comes in that hold too; a pose taken in it is off
  by about 13 degrees (`guns.lineup_redo` fixes it).
- The revolvers, the .50, the SO2, the Mauser, the WW1 rifle: recognition, place and line-up.
