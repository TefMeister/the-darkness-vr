# Stairs: why an enemy's lower body can vanish (DRK-089, F-723), and who decides what is drawn

2026-12-28, the static reader beside a live session. The game was not touched. **Nothing here was measured or run**: read
from the recompiled code and the port's source (b122). Tags: `[inferred-static 2026-12-28]` = read in the code,
`[hypothesis]` = a guess to test.

## The answer

1. **The in-sight test is `sub_826404B8`, and it answers for the WHOLE character.** All of a character's models carry one
   object number, so one box gets one yes or no. It cannot hide only the legs. `[inferred-static 2026-12-28]`
2. **It already looks from each eye's own place, through the widened view.** There is nothing left to widen for two eyes.
   `[inferred-static 2026-12-28]`
3. No test was found that drops a PART of a character by its place or by the camera. `[inferred-static 2026-12-28]`
4. So the cause is still open. Best candidate: the legs' foot placing (`sub_821BD498`), which lowers the drawn body on
   uneven ground and takes another road in the second eye. Second: the light's cutting frame, which leaves legs black, not
   gone. Both `[hypothesis]`. **One picture of both eyes, brightened, tells black from gone; do that first.**

**This corrects** the board row's first guess (sight worked out for the game's own camera) and ENGINE-DOSSIER.md lines
514-515 ("Culling uses the viewport's own frustum planes, built from the *unshifted* projection"). That was true of the
first way of making the eyes. Now the eye's shift goes into the camera's POSITION (hook on `sub_823F9B00`,
vr_probe_frame.inc) and `vr_wide_view.cpp` widens the viewport itself (`sub_8275EEF8`); the test uses both. The headset's
own head position is not given to the camera (vr_xr_head.cpp says so).

## The in-sight test `[inferred-static 2026-12-28]`

- Asked by the mesh draw `sub_825C4C50`: interface +28 = `sub_826404B8(culler, object number, result)` when draw
  parameters +52 is not 0; else +24 = `sub_82640340`, the same for a loose box. The character drawer `sub_82165D20` puts
  the object's own number (object +368) there. "No" and no light work left = the model is skipped.
- Data: `scene = *(*(culler+352)+480)`; the kept box = `*(scene+448) + number*24 + 4` (6 floats); flag byte
  `*(scene+104)+number+4` (bit 0 = never test); the object's level cells from `*(scene+460)+number*2`.
- For each cell the view has a sight cone: number at `*(view+12)` (0 = cell not in sight), planes at `*(view+28)+n*544`
  (+0 count, +32 planes). No cell passes = result +4 gets 32 = not in sight.
- The cones are made once per view by `sub_8263D028` from the camera matrix, the viewport's planes (`sub_8275FAE0`),
  near / far (+300 / +304) and screen rectangle (+316), then narrowed doorway by doorway (`sub_8263B768`, `sub_8263B028`).
  So: cells, doorways and cones. No "hidden behind something" test was seen.
- If a bigger margin is ever wanted: grow the box in `sub_82657D90(scene, number, box, flags)`.

## The box is not the pose `[inferred-static 2026-12-28]`

- Six signed bytes on the object, +344..+349 (min x y z, max x y z), in steps of 8 units; read by `sub_82390510`, written
  by `sub_823905F0`. `sub_8242F948` hands the scene that box joined with the object's box at +240..+260.
- `sub_8214C870` fills them from the models' own boxes (sideways a third of width + depth each way, up and down as the
  model has it, always including 0). A model whose lowest point is 0 to just under 8 below its origin gets a bottom of -8.
- The foot placing lowers the drawn body by up to 15 units; the box does not follow.

## Candidate 1: the foot placing `[hypothesis]` as the cause

Read `[inferred-static 2026-12-28]`:
- `sub_821BD498` runs from `sub_821CED18`, for the main view only, so once per eye. IK object = ClientData + 4384.
- Time step +1496 = now minus the last run (+1488). The port holds the game's clock for the second eye, so its step should
  be 0 (not measured). With step 0 the test "moved less than step x 100" fails even standing still, so the second eye
  always takes the "moving fast" road: it clears state bits 0x18 and 0x100 and changes this run's foot heights
  (+2152, +2088) when the state (+1684) is 1 or 2.
- The height shift +1632 lowers the whole body by up to 15 units. A zero step cannot make a not-a-number: nothing is
  divided by it and the roots are guarded.

Guess: the body is lowered but the feet are not lifted back onto the steps, so the legs stand INSIDE the stairs and the
steps hide them. That would look like "lower body invisible" both up and down.
**Against it:** 15 units is about a shin, not a whole lower body, and what I read of the second eye's road gives a wobble,
not a loss.

## Candidate 2: the light's cutting frame `[hypothesis]` as the cause

Read `[inferred-static 2026-12-28]`: for each light on an object `sub_8263FA30` makes a screen rectangle from the kept box,
the cell's box and the cell's sight rectangle; `sub_825C3918` cuts that light to it. What hangs outside gets no light: black,
not gone. The flat game would do it too.
**Against it:** if a character's origin is at its feet and its model starts there (not checked), the box reaches 8 units
lower and only about the last 7 of the 15 would go dark. A cell border running across the stairs could cut more; not checked.

## Ruled out, by reading `[inferred-static 2026-12-28]`

- `sub_825C37B0`, asked per mesh part: fixed hide masks (draw parameters +48 / +50) and flags only, nothing about place.
- The port's own hooks: `sub_825E45B8` (vr_heads.cpp) only recolours Darkness heads and always draws; `sub_821D4BC8`
  (vr_one_gun.cpp) hides held guns only: the player's, or a caller switched off with the test setting `gun.noask`.

## Live checks, cheapest first

1. An enemy on stairs, a picture of both eyes, brightened. One eye or both? Black or gone?
2. **Gone:** make `sub_821BD498` return at once for enemies (mode 0), or set ClientData+10240 bit 0x00080000 (legs' and
   arms' placing off). Legs back = candidate 1. Then try: run it once per pair, or give the second eye the first eye's step.
3. **Black:** lower the enemy's box byte +346 (one count = 8 units). Legs lit = candidate 2. Then grow the box in
   `sub_82657D90`.
4. Neither: log +1496, +1632, +1684 and leg bones 2 to 7 per eye, and the model queue's count (scene data +2176) against its
   limit (+2172): `sub_825E45B8` silently drops a model when the queue is full.

## Not read, not found

- Who sets the ground heights under the feet (+1560, +1624) and the foot-held flags 0x1000 / 0x2000 / 0x4000: looked for,
  not found. `sub_821BD498` was read to about line 1640 of 2226 in my dump; the rest (second leg, arms) was not.
- The queue's limit as a number. Whether every enemy uses `sub_8214C870` (it stands in twelve tables, not named).
- **DRK-088** (the gun jumps going UP stairs): not looked at. The board's guess stands untested.
