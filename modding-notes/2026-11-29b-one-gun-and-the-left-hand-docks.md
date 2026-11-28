# One gun in the right hand, the left hand docks on it with the left grip: port b048 (2026-11-29, `/pd`, Fable, static)

`[ID DRK-004]`. Tefa, 2026-11-29: *"can you do pd work on just getting one gun to be held in hand, and the left hand to
dock on it with LG?"* **The game was not launched; nothing here has been run.** Test copy `build-test-b048` (in the
game's non-Steam folder), saved `one gun/v0.1.0-b048`. It contains port b047 (the snake ride watch, DRK-019).

## What was known

The two pistols are one weapon in the data; clearing the character flag `dualwieldsupported` before any draw still
brought the pair out `[disproved 2026-11-14, live]`. Left open then: "the left gun's model / its slot in the per-hand
weapon data".

## Found: where the held guns are drawn `[inferred-static 2026-11-29]`

- Both character renderers, `sub_82165D20` (called from `sub_8210F698` / `sub_82117530`) and `sub_82129D90` (a vtable
  entry, no direct caller), draw the held items from **"attach model" records in the character's ClientData**:
  record A at CD + 9760, record B at CD + 9872 (112 bytes apart), a third at CD + 10128.
- In a record: + 42 the model number (u16; so CD + 9802 / + 9914), + 50 the attach point on the body, + 59 the bone the
  item rides on (the item's + 474 and + 483, dossier 6j), + 36, + 54, + 64 copied to the draw entry. Per record the
  renderer also tests a flags byte (CD + 10064 for A, + 10104 for B: bit 0x02 must be clear, bit 0x08 set), a hide mask
  (CD + 388 | 404 | 408: bit 0x80000000 for A, bit 0x20 for B) and takes a fade byte (CD + 8232 / + 8233).
- For each record it calls **`sub_821D4BC8`(r3 = the record, ..., the model stored through the pointer its caller left
  at 84(r1))** and skips the drawing (`sub_821D4E18`) when that answers 0. `sub_821D4BC8` answers 0 by itself when the
  model number names no model: it stores 0 through that pointer and returns 0. That is the game's own "this hand is
  empty" answer, and all its 11 callers have to cope with it.
- `sub_821D4660` (under it) places the item: the body's attach point through the record's bone; **bone 22 is treated
  specially, through bone 16**, and bone 16 is the right hand ("R_", `[verified-live 2026-11-15, n=1]`), so bone 22 is
  expected to be the right hand's weapon bone `[inferred-static]`.
- Which record is the left-hand gun was NOT read from data: A is drawn first and has the first hide bit, B the second,
  and the fire path has slot 0 = primary, slot 2 = the secondary, left-hand gun (dossier 6j, `[hypothesis]` there). So
  **B = the left-hand gun `[inferred-static]`**; the first run's `[GUN]` line settles it.

## Built: port b048 `[compile-verified 2026-11-29]`

1. **`gun.one` (DK_VR_ONE_GUN, default 1), `vr_one_gun.cpp`:** a hook on `sub_821D4BC8`. For record B (`gun.entry`
   1; 0 = record A) of a ClientData of the player's kind (the hand hook hands over every hand-IK object whose
   ClientData vtable is the player's, fresh for 1 s) it gives the empty-hand answer, but only while the other record
   holds a model too (never the only gun in the hands). Nothing in the game's data is changed, so switching it off
   live brings the pistol back. The hook is in the link map from `vr_one_gun.cpp.obj` `[measured]`.
   - Log: `[GUN] the player's held-item record A / B (...): model, bone, attach point` whenever one changes. Readouts:
     `gun.hidden`, `gun.bone_a`, `gun.bone_b`, `gun.model_a`, `gun.model_b`.
   - With `gun.one` on, **left grip + left trigger no longer fires the left gun** (`vr_quest_controls.cpp`, a new
     `one_gun` input; the left trigger alone is still the power). Controls suite: 23 of 23, two new cases
     `[verified-numerically 2026-11-29, the shipped file]`.
2. **`dock.on` (DK_VR_DOCK, default 1), `vr_gun_dock.cpp` (pure logic) + the hand hook:** while the left grip is held
   with the left controller within `dock.reach` (8 world units, about 20 cm) of the dock spot, the left hand's IK
   target is the spot and the hand keeps the turn it had against the gun at that moment: it rides with the gun as one
   piece until the grip is let go (or no gun is out, or a controller is lost). The spot is `dock.x / .y / .z` = -1.2,
   -0.6, 0.6 world units (about inches) along the right controller's right / up / pointing axes from its grip point:
   **first guesses for a support hand beside the right hand, to be set in the headset.** Only with `gun.one` on.
   - Tested on the shipped file (`port-project/tests/gun_dock/`, 15 checks: either order of squeeze and approach, 40
     steps of the gun turning and moving with the left controller far away and turning by itself, place to 0.000000
     units, axes to 0.000004, release, a lost gun, the reach's edge) `[verified-numerically 2026-11-29]`. The ground
     truth there is built on its own (Rodrigues' turn of each vector).
   - Log: `[DOCK] the left hand docked on the gun / let go of the gun`. Readouts: `dock.docked`, `dock.grip`,
     `dock.dist`, `dock.count`.
   - BeG0nE's Ghost Hand is handed the dock spot as "where the hand is meant to be" for a docked left hand, so a dock
     does not read as the hand trailing the controller.

## The one run (simulator first), and what each outcome means

`build-test-b048`, NY3_Mansion by the level jump (`dk_place.py --keep`), the pistols out.

| seen | means |
| --- | --- |
| a `[GUN]` line for A and one for B, `gun.hidden` rising, one pistol, in the right hand | it works; B's bone is the left hand's weapon bone (write it down) |
| the RIGHT pistol is gone, the left one drawn | the records are the other way round: `gun.entry 0`, and make that the default |
| both pistols drawn, no `[GUN]` line | the drawn ClientData is not one of the hand hook's player objects: pick the player another way (the camera's own character) |
| both drawn, `[GUN]` lines there, `gun.hidden` rising | something else draws the gun too (a first-person pass): find that caller |
| the left pistol gone, but a muzzle flash or shell still appears at the left hand | the left gun still fires: look at who presses slot 2 |

Then the dock, with VR Bench: the left controller brought next to the right one, the left grip squeezed: `[DOCK]
docked`, `dock.docked` 1, one picture with the left hand on the gun; move and turn the right controller: the left hand
goes with it; let the grip go: free. Left grip + left trigger: the left magazine's count (ClientData + 0x1BC4) must
not go down.

## Not established

- Which record is the left hand's (above). What the third record (CD + 10128) holds.
- How the free left hand LOOKS: the animation still holds it as if around a pistol, and the fingers follow the pose
  slot of the held gun. A pose for the free and the docked left hand is a Hand Poser job (Tefa's rule: pose and zone
  work goes through the poser apps); the dock spot and reach belong in Grip Zones later.
- Whether the game keeps the left pistol's ammunition and reload as a pair (the HUD shows two counts): untouched here.
- The dock does not steady the aim yet (the shot still follows the right-hand gun's barrel alone, DRK-013).
- Other dual weapons later in the game: the rule hides record B whenever both records hold a model, whatever the gun.
