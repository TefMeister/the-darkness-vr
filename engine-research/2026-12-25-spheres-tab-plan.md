# The app's Spheres tab on The Darkness's port: the plan (DRK-039)

2026-12-25, Build PC, Fable, /pd. **A plan. Nothing built, the game not launched.** Read for it: enhanced-vr-presence
`app/TabSpheres.cs`, `HandZones.cs`, `GunShapes.cs`, `Link.cs`, `Shell.cs`; Village's readers `fingerwall.cpp`,
`gunshapes.cpp`, `solids.cpp`, `fingermath.h` (visceral-re8-vr `dev-archive/rebuild2/native/src/`); the port's
`vr_fingers*.{h,cpp}`, `fingermath.h`, `vr_body_touch_logic.h`, `vr_evp_link.cpp`.

**It still waits** behind the wear of the finger collision (b087, DRK-043, never worn): the three files only change
the sizes and places of shapes that collision uses. Build 1 below can be built and desk-run before that wear, because
with no `handzones.json` in the data folder it changes nothing.

## 1. What the tab writes, and what a port has to do with it `[inferred-static 2026-12-25]`

Three files in the game's data folder (for the port: `reframework/data/` beside the exe, where the app already writes).
Each is read again when its time stamp changes; a file caught half-written is skipped until the next look.

| File | List | A sphere rides | Who meets it in Village |
| --- | --- | --- | --- |
| `handzones.json` | `zones` | `arm` L / R + `shape` 0..16: one of the arm's 17 bones | the OTHER hand's fingers, as extra shapes of that arm |
| `gunshapes.json` | `guns` -> `<gun id>` -> list | `on`: a joint of the gun by name, "" = the gun itself | every finger of both hands (measured; the bend is RE8-199) |
| `solids.json` | `spheres` | `on`: a body joint by Village's name, or `world` with `wx wy wz` | each hand as one ball, pushed out |

Every sphere: `x y z` metres in its frame's own axes from the frame's origin, `r`, `len` (0 = a ball, else a tube with
round ends), `yaw` / `pitch` degrees that turn the tube's line, `nodes` (small balls of their own, `x y z r` from the
sphere's middle in the same frame), `rgb`, `name`. The file's `sel` / `node` say what is picked, `show` whether drawn.

What the app reads back from `evp_state.json` (`Link.cs` 300 to 322, key for key):
`"handzones":{"n","sel","sel_ok","sel_at":[3],"sel_q":[4]}`,
`"gunshapes":{"gun":"<id>","joints":"<comma list>","n","sel","sel_ok","sel_at","sel_q","l_mm":[5],"l_with":[5],"r_mm":[5],"r_with":[5]}`,
`"solids":{"n","shapes","world_near","sel","sel_ok","sel_at","push_mm":[2]}`, and `"spheres"` in `"tabs"`
(`Shell.cs` `TAB_KEYS`; the port's list today: zones, poses, weapon, holsters, collision, freeze, game).

## 2. The one hard part: "the joint's own axes" on another engine's bones

In Village a sphere's frame is literally the engine joint's rotation (`fingerwall.cpp` `add_handzones`: the offset is
turned by the joint's quaternion; tilt is about the joint's own x, turn about its own y; with no turn the line lies along
the bone). The Darkness's bones have other axes (its fingers curl about X, the Hand Poser run of 2026-11-15), so reading
the raw bone matrix would make every slider mean something else here: "left / right" would move a sphere along the
finger.

**Decision: the port builds each frame from the hand's shape, not from the engine's axes**, so that a number means the
same on both games:

- the origin = the bone's first joint (as in Village);
- one axis = along the bone (first joint to the next joint; for a tip, the last bone's own line);
- one axis = the finger's bending line (the port already has it in the world each frame: `dkfingers::Hand::axis`);
- the third = their cross product; the three made square again (Gram-Schmidt, the bone's line kept).

Which of Village's x / y / z each of those is, is ONE table of three signed axes for fingers, one for the thumb, one for
"hand" and "forearm". Village's bending line is the joint's local z (`fingerwall.h`, stage 3). **To be read before
building, no game needed:** which local axis runs along the bone in Village's finger, palm and forearm joints (the rest
pose's child offsets in Village's skeleton notes, or one `reframework_inspect_object` line from any saved state dump).
`sel_q` = this frame as a quaternion, since the app's own 3D view turns by it.

The same builder serves the gun (the part bone's three rows, made unit) and the body. Units: the files are metres, the
port's world is units of 1 / 39.37 m (`vr_body_touch_logic.h`): one constant, at the edge, as `vr_fingers.cpp` does today.

## 3. The files to write

1. **`fingermath.h`: bring the port's copy up to Village's** (the port's is of 2026-12-16; Village's has since gained
   `Tube::air`, `Arm::extra[EXTRA_MAX]` / `extras`, `shape_at`, `shapes_of`, `measure_tubes(..., first_bone)`).
   Copy whole, as the port's header says it is ("Village's, whole and unchanged"). `tests/fingers` must give the same
   numbers as before (air 0, no extras).
2. **`vr_spheres_logic.h/.cpp`** (new, pure, no SDK): `Frame {origin, x, y, z}`; `FrameOfBone(first, next, bend_line,
   table)`; `Place(sphere, frame) -> tubes` (the sphere, then one ball a node), sum for sum Village's: centre = origin +
   the offset in the frame; line = the frame's "along" axis, tilted about x then turned about y when either is not 0;
   ends = centre -/+ line * len / 2. `QuatOf(frame)`. `PushOut(ball, tubes)` for the body and world (Village's
   `solids::push_out`).
3. **`vr_spheres.cpp`** (new): reads the three files with the reader `vr_gun_poses.cpp` already has for pose files;
   keeps the parsed lists; each frame, after the Hand Poser link's re-compose (the same point `vr_fingers.cpp` measures
   at: the joints as drawn), places them; hands the results on:
   - hand spheres -> `Arm::extra` of that arm, before `dkfingers::Step`;
   - gun shapes -> `dkfingers::Hand::thing[]` of BOTH hands in place of today's one gun tube (`kWithGun`) when the gun
     in hand has any in the file, else the old tube stays. `kThings` 48 -> 96 (64 shapes a gun + the heads);
   - body and world -> a list `vr_body_touch_logic` pushes each hand's ball out of, after its own head and chest (so a
     file with no body spheres changes nothing).
   Switch `DK_VR_SPHERES` (0 = none of it), each kind also off by the bridge (`spheres.hands / gun / solids`).
4. **`vr_evp_link.cpp`**: the three state objects of section 1 and `"spheres"` in `tabs`. `gunshapes.gun` = the gun
   table's name of the gun in hand (the state's `gun` stays the number); `gunshapes.joints` = the names of that gun's
   moving parts from `vr_gun_table` / `vr_gun_model_logic` (slide, magazine, pump, bolt ...), so a shape put "on" the
   slide rides the slide, as b093 already moves those bones.
5. **`dk_spheres.py`** (new run script, in `build-scripts`): writes small test files, reads the state, see section 5.

## 4. The body: what Jackie has

`solids.json` names Village's joints (`Head`, `Neck_0`, `Spine_2`, `Spine_0`, `Hip`, shoulders, upper arms, thighs,
shins, feet: `TabSpheres.cs` `SP_BODY_JOINTS`, fixed in the app). The port needs a table from those 15 names to Jackie's
bones. Known today: hands 16 / 21, forearms 14 / 19, finger roots (`vr_fingers.cpp`). **To be read before building, no
game needed:** the first-person skeleton's bone names (`staging/the-darkness-vr/gun-model-2026-12-02/bones.py` on
Jackie's model). Two outcomes:
- the bones are there and move with the drawn body: map them;
- the first-person model has no spine or legs worth the name (the body touch of 2026-12-02 works from the camera for
  exactly that reason `[hypothesis]`): head, neck, chest, stomach and hips get frames made from the camera and the body's
  up, as `vr_body_touch_logic` does now; upper arms from the elbow and shoulder the hand solver has; legs are left out,
  and the state's `solids.n` counts only what is placed, so the app's line shows it.
`world`: a fixed point. The app takes it from the state's `rhand_w` / `lhand_w` (room metres here, not game world), so
the port has to turn it into the game's world when the sphere is first seen and keep that: one more key in the file
would be the app's job; simpler: the port keeps its own small side file `solids_world.json` (sphere name -> world place)
written the first time a world sphere appears. A world sphere counts only within 3 m of the player, as in Village.

## 5. Three builds, each small, each with its own run

| Build | What | Number tests (no game) | Desk run (simulator, `dk_spheres.py`) |
| --- | --- | --- | --- |
| 1 | `fingermath.h` brought up; hand spheres; `handzones` in the state; the tab | the frame builder (a made-up hand: x moves across the finger, y off the pad, z along it, by the table); `Place` against Village's sums copied into the test; no file = `tests/fingers`' old numbers bit for bit | a 3 cm ball on the left index tip: `sel_ok`, `sel_at` within 1 cm of the tip's own place; the right hand's fingers brought to it bend 3 cm sooner than without (`fingers.gap_mm`); file removed: as before |
| 2 | gun shapes, both hands, `gunshapes` in the state | a tube "on" the slide follows a made-up slide bone; with no shapes for this gun the old gun tube is the list | 1911: one tube along the slide: the left fingers stop on it (`l_mm`, `l_with`); rack the slide with `dk_parts.py rack`: `sel_at` moves back with it; another gun in hand: the list changes with `gunshapes.gun` |
| 3 | body and world, `solids` in the state | `PushOut` against Village's; a ball inside two shapes settles | a chest ball larger than today's capsule: the hand stops further out (`push_mm`); a world ball made at the right hand stays put when the player walks 1 m |

Each build: every number test of the port, then the build, then the run, then `dk_moves_all.py` once (nothing of b093
broke). Tefa's part is small and comes last, at the monitor with the app: make a sphere on a finger, a tube on the
slide, a ball on the chest, and say whether each slider moves it the way its label says (that is the check on section
2's table).

## 6. What will not be there: the spheres in the picture

Village draws every sphere in the game's own picture. The port cannot draw a shape at a world place (PORTING.md, "the
zone spheres"; the reader's `2026-12-11-reader-sphere-routes.md`). So `show` does nothing here at first: the app's own
3D view shows the picked sphere on its bone, and the state's `sel_at` lets the app's camera helper look at where it is.
Seeing them over the hands in the headset is the open spheres route (rings from Window View's headset layer, or the
port's quad layers), its own job, not part of this one.

## 7. Not established

- Section 2's axis table: read first (Village's joint axes), then confirmed by Tefa's look in build 1. If Village's
  hand joints turn out not to share one convention across fingers, the table grows to one row a bone; the builder stays.
- Whether Jackie's first-person model has body bones (section 4).
- Whether the left hand's fingers already meet the gun in the RIGHT hand through `thing[]` in every state (docked hands
  are skipped on purpose: `skip_arm`); build 2 must keep that skip.
- Cost: up to 64 gun tubes x 10 fingers a frame is the same sum Village runs; not timed on the port.
- A sphere file made in Village does not carry over: the shapes differ per game and each game has its own data folder.
