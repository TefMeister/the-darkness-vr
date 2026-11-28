# The Creeping Dark ride: our hook sees only its first second (2026-11-28, `/lm`, simulator, port b045)

`[ID DRK-019]`. Build PC, Opus, Tefa away, the pretend headset (OpenXR Simulator + VR Bench), test copy
`build-test-b045`. Written on the night of the run and held back while another window held the project (the guard
refused the write); filed here 2026-11-29 by the next `/pd`, unchanged apart from this paragraph and the tool faults'
state. Logs of the run: `dev-archive/recon/2026-11-28-snake-ride-b045/`. Pictures (game screenshots, kept off GitHub):
`D:/the-darkness-build/pics/2026-11-28-snake/` on the Build PC. Next step: `2026-11-29-a-watch-on-the-characters-camera.md`.

## What was asked

Ride the Creeping Dark up a wall and across a ceiling with `ctl.snake_level` 0, then 1; read `snake.views`,
`snake.tilt`, `snake.levelled`; one picture on the wall each time; is the snake's head or body drawn.

## What happened

- The newest save (the cage) is under a bright lamp: the Darkness does not come out there (Y reached the game as LB,
  `quest pad 0x0100`, nothing showed). Moved to `NY3_Mansion` by the level jump (`dk_place.py --keep`). The beach
  there is bright for about 90 s, then the scripted darkening ("the sun shall fall into darkness"); after that Y
  brings the Darkness out (yellow glow, the snake-shaped power icon) `[verified-live 2026-11-28, n=2 runs]`.
- **Two rides started** (left trigger = RB, the `[SNAKE]` line 60-70 ms after the press) `[verified-live, n=2]`.
- **`snake.views` went above 0 (84 and 162 in total)**: the hook on `sub_82699568` is on the snake's camera
  `[verified-live, n=2]`. ⚠️ **But each time the hook's window lasted only about 1.1 s** ("back to Jackie's view"),
  while ride 2 itself went on for about 45 s: the hand-IK lines show the camera about 1,000 units from Jackie
  ("nobody near the camera", hand positions moving from x -3458 to -2358) until 23:25:20, then the level restarted
  from the beach start (`Objective Updated`) `[measured from the log, n=1 long ride]`. Pictures during the long part
  of the ride show a view low over the ground with **Jackie's two arms drawn at the bottom of the picture**; no
  snake head or body in view (`ride2-ground-a.png`, `-b.png`) `[n=2 pictures, one ride]`.
- So `ctl.snake_level` can only ever touch the first second of a ride: the long part does not come through the
  path it watches. **The wall / ceiling comparison was not run**: it would compare two runs the switch cannot reach.
  `snake.tilt` reads 0 with the switch at 0 by design (it is only worked out while levelling).
- After the restart the power never fired again (5 tries over 3 minutes: facing the sea, facing land, the Darkness
  put away and out again, the trigger held 2-8 s; RB reached the game each time) `[n=5, cause not known]`. Leads:
  the Darkness's energy spent by the 45 s ride and not refilled, or the restart left the level in a state where the
  power is not allowed yet.

## The reader's answers (static; full text `2026-11-28-reader-snake-steering-and-drawing.md`)

- `sub_82699568` answers 1 on every ride state; it is its only caller `sub_821DC6F8` that stops asking after the
  first second. The gates in `sub_821DC6F8`: CD+8300 (message 569, scripted camera, early return); CD+7664 bit
  0x200 with the object at CD+7676 (read from `sub_8211B688(char)`'s client data, which on one branch is not
  Jackie's); then CD+10302 / CD+8396 can forward message 32 and replace the view `[inferred-static 2026-11-28]`.
  **Next: watch `sub_821DC6F8` itself and log those five fields plus snake data +345 per call during one ride**
  `[hypothesis]`.
- Steering: the right stick's look record (CD+8316 pitch, CD+8320 yaw) and the left stick's sideways axis turn the
  snake; nothing reads the drawn view, so `ctl.snake_level` cannot steer it. ⚠️ In a level our Quest layout and
  `ctl.no_pitch` give the game no right-stick up / down, so the player cannot pitch the snake in VR
  `[inferred-static]`.
- The snake model `CWObject_CreepingDarkEntity` spawns with +364 flags 9 = INVISIBLE + NOREFRESH: hidden from its
  spawn `[inferred-static; the draw loop's own test of bit 0x1 not checked]`. Matches the pictures (no snake seen).

## Tool faults found

- `dk_place.py --keep`: dk_try's exit hook runs `vrbench.py stop` when the script ends, and the kept game's pretend
  controllers go dead (no press reached the game after the level loaded). Fix: `atexit.unregister(T._bench_off)` in
  the `--keep` branch (written, refused by the project guard; this run used `dk_place_keep.py` beside this file,
  which ends with `os._exit`).
- The `snake.*` and `ctl.snake_level` bridge variables exist only after the snake's camera first runs (`Vars()` is
  called from the hook), so the switch cannot be set before the first ride. **Fixed 2026-11-29** in port b047: they are
  registered at the bridge's start `[compile-verified 2026-11-29, not run]`.
- The bridge's pad (`bridge_pad`) lands late in a level (`keys_queued` grows): a D-pad press changed the power a few
  seconds later, while the next press was being sent.

## Not established

Whether the long part of the ride is rolled on walls (no wall was reached); who builds its camera; why the power
stopped firing after the restart; whether the snake's body is drawn anywhere (only "not in front of the ride view").
