# One gun runs: the body that is drawn is a second copy of the player (port b049, 2026-11-29 ~19:45-20:10, `/lm`, Fable, simulator, Tefa away)

`[ID DRK-004]`. Tefa, 2026-11-29: *"can you work on the darkness for that time, stuff that doesn't need me present?"*
Five simulator runs in NY3_Mansion (the level jump, `dk_place.py --keep`), nobody in a headset. The game was closed by
its own window after each run. Port **b049** = b048 + the three changes below. Test copy `build-test-b049`, installed
as `build-home-xr-b049` (the Desktop icon starts it), saved `one gun/v0.1.0-b049`. **Not worn.**

## What the first run of b048 showed

- `[GUN]` lines for both records: **record A = model 124, bone 22, attach point 0; record B = model 124, bone 23,
  attach point 1** `[verified-live 2026-11-29, simulator, n=5 runs]`. `gun.hidden` rose (700 in a few seconds).
- **Both pistols were still drawn**, with `gun.one` 1 and 0, and with `gun.entry` 0 `[verified-live, n=1 run, 3 pictures]`.
  That is the note 2026-11-29b table's fourth row ("something else draws the gun too").

## Why: the drawn body is another ClientData

A test readout (who calls `sub_821D4BC8`, from where, about which record) gave, in one run `[measured 2026-11-29]`:

| called from | in | asks about |
| --- | --- | --- |
| 0x82164BB0 | `sub_82164A88` | records A and B of the ClientData the hand hook meets (once a frame each): this is where b048 answered "empty", and it draws nothing |
| 0x821680D0 / 0x82168284 | `sub_82165D20`, the character drawer | records A and B (+ 9760 / + 9872) of a **different** object: same model 124, same bones 22 / 23 |
| 0x821B840C, 0x821B8EF8, 0x821BA3D0, 0x821BA494 | `sub_821B8300`, `sub_821BA330` | other characters' records (models 1849, 1021, bone 22) and record A of the hand hook's object |

- Answering "empty" to the call from 0x82168284 alone took the left pistol off the screen and left the right one
  `[verified-live 2026-11-29, simulator, n=1, picture]`. So **record B is the left-hand gun, bone 23 the left hand's
  weapon bone, bone 22 the right hand's** `[verified-live, n=2 runs]`.
- The drawer's object is 9872 below its record B, and its first word is the player's vtable 0x82061FE0 (b049 hides on
  that test, and it hides) `[verified-live, n=2 runs]`. The hand hook's player object and the drawn one are two
  ClientData of the same kind: the hand IK solve runs on one, the picture is made from the other.
- `[disproved 2026-11-29, live, n=1]` Skipping the two `sub_821D4E18` calls that follow in `sub_82165D20` (0x82168128,
  0x821682DC) left both pistols on the screen. So that call is not what puts the pistol in the picture; the answer of
  `sub_821D4BC8` is what counts. What `sub_821D4E18` adds was not looked at.

## Port b049 `[verified-live 2026-11-29, simulator]`

1. **One gun on the drawn body (`vr_one_gun.cpp`).** A call from one of the character drawers' two record calls
   (`sub_82165D20`: 0x821680D0 A, 0x82168284 B; `sub_82129D90`: 0x8212ADFC A, 0x8212AF50 B, not seen called in these
   runs) is taken by where it comes from: the ClientData is the record minus 9760 / 9872, and it is the player's when
   its vtable is 0x82061FE0. Readout `gun.drawn_cd`. Result: **one pistol, in the right hand** (n=2 runs, pictures).
2. **The dock's "a gun is out" (`vr_hand_ik.cpp`).** The pose number (ClientData + 0x1BE8) read **0 with the pistols
   out** in this level (`pose.held` 0, `[measured 2026-11-29, n=3 reads]`; on 2026-11-10 it read 6 in another save), so
   the dock never caught. Now: the right hand's record A holds a model. The pose slot's own use of that number
   (`pose.auto`) is NOT changed and is suspect for the same reason: see "Not established".
3. **The test readout stays in, off:** `gun.dump` 1 writes the callers' table to the log once (`[GUNWHO]`),
   `gun.noask` bit k answers "empty" to every call of row k.

**The dock, run with VR Bench (`dk_dock.py`, new):** the left controller 7 cm from the right one, the left grip
squeezed: `[DOCK] the left hand docked on the gun (the left controller 1.8 units from the spot ...)`; the right
controller then moved 13 cm and turned 25 degrees with the left controller left where it was: the left hand's target
stayed beside the right hand's (1.4 units apart; the controller itself 7.2 units from the spot), picture taken; grip
let go: `let go of the gun`. **4 docks in 5 squeezes** `[verified-live 2026-11-29, simulator, n=5]`; the one miss was
the first squeeze of the run, 3 s after the first shots (cause not known; the gun may not have been out yet).

Left grip + left trigger, away from the gun: no `[SHOT]` line and no pad line in the log `[verified-live, n=1]`. The
left magazine's number was NOT read (the bridge has no memory read in this build); and the reader found the check in
note 2026-11-29b names the wrong counter: ClientData + 0x1BC4 is slot 0 = the RIGHT magazine, + 0x1BC6 the left
(`engine-research/2026-11-29-reload-and-ammo-static.md`, `[inferred-static]`).

## Seen in passing

- The pistols stay out for at least 20 s without firing in NY3_Mansion (KNOWN.md's "put away after a few seconds" was
  the cage save).
- With the simulator's pretend controllers the left hand is still held as if around a pistol when it is empty.

## Not established

- Nothing here was worn. How the one gun and the dock feel, and where the dock spot must be (`dock.x / .y / .z`,
  `dock.reach`: first guesses), is Tefa's headset row.
- Why the pose number read 0 with the pistols out here. If it is 0 in real play too, the hand pose slot does not
  follow the gun (`pose.auto`, b019): one read of `pose.held` in the headset run settles it.
- `sub_82129D90` (the other character drawer) was never called in these runs; its two addresses are in the rule from
  the code alone `[inferred-static]`.
- The first-squeeze miss (above). Other dual weapons later in the game.
- The left pistol's rounds: stranded or not (the reader's file, point 4). The hand reload is the next job (DRK-015).

**Correction 2026-12-28:** the question from 0x82164BB0 is not one that draws nothing: `sub_82164A88` draws the red laser dot, once a hand and picture (`engine-research/2026-12-28-reader-pointers.md`).
