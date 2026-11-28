# DRK-013: where a shot gets its start and direction; the pistols already fire along the barrel (2026-11-28, /lm, Fable, simulator)

The job: aim the SHOT, not the view (note 2026-11-28b, last section: writing the view angles is a dead end).

## What was found

The fire path, from the weapon item down (static read by the session's reader, dossier 6j; then seen live):

1. The weapon item's activate (`sub_8232D030` for guns) -> `sub_82325E70` -> **`sub_82325770`**(item, r4 = a 4x4
   matrix, r5 root, r6 = the owner's object number, r7, r8, r9). Every shot of every character goes through it
   `[verified-live 2026-11-28, n=3 runs, about 150 calls: the player's object 2559 and two enemies]`.
2. That matrix is the **camera's**: its start point was the camera's place to 0.0-0.3 units and its row 0 the view's
   forward, in all of the player's shots `[measured 2026-11-28, n=8 shots]`.
3. The gun's spawn (`sub_8232C670`) asks **`sub_822C3778`** for the gun model's muzzle matrix (the hand's bone), takes
   the START from it, and the DIRECTION either from the handed-down camera matrix or, when the item's flag
   0x10000000 (item + 580) is set and an animation test passes, from the muzzle matrix too `[inferred-static]`.
4. **`sub_82325530`**(r6 = the final matrix) makes the projectile; it flies along row 0 `[inferred-static]`.

**For the pistols the second case is live.** The pistols are `CRPG_Object_Gun` (vtable 0x8206F578), item + 580 was
0xB2202629 (the flag is set), and in every shot the final matrix's row 0 was exactly the muzzle matrix's row 0, with
the start at the muzzle; what the camera matrix said changed nothing (the first build of this sitting rewrote the
camera matrix's rows to the controller's and the final direction did not move)
`[measured 2026-11-28, simulator, n=7 shots in 2 runs]`.

So: **the pistols' bullets already leave the muzzle along the gun model's own barrel. The camera is not in it.** In
VR the gun model sits in the hand the controller moves, so the shot already follows the controller, by the hand
pose. Tefa's "hands and guns aim a little to the right" is then the angle between the posed gun and his line of
sight, not a camera matter `[hypothesis: nothing was measured in the headset]`.

## The "gun direction" of the earlier builds was the controller's HANDLE

`dkctl::NoteGunDir` is given `ControllerAxes`' third row: minus the grip pose's Z. In OpenXR that axis runs along
the controller's handle (little finger to thumb), not along a barrel. Measured: the muzzle matrix's row 0 stayed
89.76 degrees from it at four controller angles (rigid, as it should be: the hand turns with the controller), and
on the pretend headset, where the controller is held level, the pistols point at the floor (seen in the bridge's
picture, with the muzzle flash) `[measured 2026-11-28, simulator]`. So designs 1 to 5 of 2026-11-28 (ports b041,
b042) turned the game's view toward the handle's axis, not toward where the gun pointed. It does not change their
verdict (turning the view angles turns the body) but it explains part of the havoc.
`[disproved 2026-11-28: "dkctl::NoteGunDir holds where the gun points"]`

## What was built: `vr_shot_aim.cpp` (new), port b044

Three hooks, all working only inside a shot whose handed-down matrix starts within `shot.near` (8) units of the
camera (the player's; an enemy's starts at his own eyes):

- `shot.aim = 0`: the game's own.
- `shot.aim = 2` (**port b044's setting**, `DK_VR_SHOT_AIM`): the direction is the muzzle matrix's row 0 (the
  barrel), turned by `shot.trim_yaw` / `shot.trim_pitch` degrees (right / up), written into BOTH matrices the
  spawn may read, so it holds for the pistols and also for a gun whose shot would otherwise take the camera's
  direction. With the trims at 0 the pistols shoot exactly as before.
- `shot.aim = 1`: the direction is the controller's handle axis. A test only (it proved the override decides the
  projectile's direction); wrong for a real controller.
- `shot.log = N`: N `[SHOT]` lines (who fires, the matrices). Readings: `shot.calls`, `shot.set`, `shot.obj`,
  `shot.barrel_off`, `shot.final_off`.
- The caller's matrix is put back after the call (it is the character's cached camera matrix).

Simulator, test copy `build-test-b044` `[measured 2026-11-28, n=1 run each]`:
- `shot.aim=0`: final direction = the muzzle's row 0 (0.075 0.465 -0.882), start = the muzzle.
- `shot.aim=2`, trim 10 degrees right: the final direction was the barrel's turned 10.0 degrees to the right
  (60.8 -> 50.8 degrees in the level's plane), the same in both shots.
- `shot.aim=1`: the final direction was the controller's to 0.03 degrees.
- The installed port b044 folder, started by its own script: `shot.aim` 2, 2 shots, 2 held to the barrel,
  `aim.gun` 0.

**Port b044** (saved build b045) = port b043 + the new exe (97b3acc157f1ac3c...) + `DK_VR_SHOT_AIM = "2"` and the
two trims (0) in the headset and the simulator start scripts. The Desktop icon starts it.

New tool: `dev-archive/build-scripts/dk_shoot.py` holds the two pretend controllers at chosen angles and pulls a
trigger (`--down 0.7` keeps the hands out of the picture).

## NOT established

- **Anything in the headset.** Where the shots land against where Tefa sights along the gun: the two trims are for
  that, live, and they are 0.
- Whether the animation test behind the flag ever fails for the pistols in real play (then the game's own shot
  would take the camera's direction; with `shot.aim=2` it cannot).
- Every other gun (shotgun, rifles): not fired. For them `shot.aim=2` assumes row 0 of their muzzle matrix is the
  barrel, as it is for the pistols `[hypothesis]`.
- The left gun: on the pretend headset the left trigger fired no gun (4 pulls, no shot call). With
  `shot.left=2` the hook would pick the controller nearer the muzzle; untested.
- The spread: every logged final direction was the barrel's exactly, so the spread was 0 in these shots (first
  shots after a pause); a run of fast shots was not looked at.
- The projectile's flight after it is made (homing, aim assist on the projectile) was not read.
- The game's crosshair and the aim assist still follow the camera.

## Things that went wrong on the way

- Pictures of bullet marks on the floor proved nothing (the view sways, the floor texture is pocked); the numbers
  from the spawn's own matrix did.
- The save's spot has two enemies behind bars who kill a standing player in about three minutes; each test run
  was kept under that.
- A patch script typed straight into the shell broke on its quotes; written as a file instead.
- `img.py` reads `.text` / `.data` through the section table and gets them wrong (the reader's finding, dossier
  6j): `fn.py`'s constant notes for `.data` are not to be trusted until that is fixed.

After the port was built the item offsets in `vr_shot_aim.cpp` (392, 474, 483, 580) were given names; the file compiles `[compile-verified 2026-11-28]`, the installed exe is the build before that renaming (same numbers).
