# 2026-12-28b: b118 to b120 run on the pretend headset: spheres, the body's widths, and the Timings tab (DRK-039)

Build PC, /lm, Opus (started on Fable), the OpenXR Simulator with VR Bench, NY3_Mansion. Nobody in the headset. Tefa: *"please
work on bringing full functionality of EVP to the darkness"*; on the kick: *"only the gun as in village"*.

## In plain words

The app's Spheres, Body and Timings tabs now work on The Darkness on the pretend headset. A shot can be held on a frame, played
slowed, and the gun kicks back in the hand; the bullet still goes exactly where the controller points. The installed game is
still b116; b120 is saved beside it.

## What ran

| Build | What | Result `[verified-live 2026-12-28, simulator]` |
| --- | --- | --- |
| b118 | `dk_limbs.py` put / check / clear (hand +25 %, forearm +20 %) | FAILS=0. **THE PROOF: both hands drawn at 1.250, asked 1.250**; after clear 1.000 (n=2 puts) |
| b118 | picture pair, same pose, with and without the file | sleeves thicker, hand clearly bigger, in the same place (n=1 pair) |
| b118, b119 | `dk_spheres.py` put / check / clear | FAILS=0 on both; the ball 7 to 11 cm from its hand's controller |
| b119 | the fingers with and without a ball (`dk_fingers.py glide`) | an 80 mm ball on the left hand: the RIGHT hand's fingers bend up to 10 degrees out of it; without it 58 to 68 of room and no bend (n=1) |
| b119 | `dk_moves_all.py`, seven guns | .50 33 of 33, SO2 33 of 33, assault, tactical, both shotguns, SMG 8 of 8 each |
| b120 | `dk_kick.py` on the .50, the SMG with a burst, the assault rifle, the combat shotgun | FAILS=0 on each |

Number tests: 31 folders of 31 pass (`tests/run_all.py`), `tests/shot_clock` new with 35 checks.

## b119: the bridge's table of values was full (a fault back again, F-157's)

`fingers.*`, `shot.*`, `gunaim.*` and the Collision tab's finger rows did not exist on the bridge in b117 / b118: the table held 512
values and refused the rest without a word. The features ran; the app and the checks could not see them. Now 1024, and the bridge's
`info` says `vars_max` and `vars_refused` and names the first one refused. b119: 608 values, 0 refused `[measured 2026-12-28]`. The
bridge's source is not in this repo: the change is kept as `dev-archive/port-project/bridge-1024-values.patch`.

## b120: the Timings tab

`src/vr_shot_clock_logic.*` (the rules), `src/vr_shot_clock.*` (the wiring), switch `kick.on` / `DK_VR_KICK`.

- **A shot's frames are a clock of ours**, 1/60 s each, 20 frames or two past the last kick key.
- **The kick** (`kick.json`, Village's format and built-in: 2.5 cm, 0.6 cm, 7 degrees at frame 2, home at 10) is laid on the right
  controller's place and axes in `Feed()`, after the Weapon tab's aim and the two-hand aim, before the body touch and the dock.
  So the gun, its hand and a docked left hand ride it (left hand 4.8 cm on the rifle, its distance to the right hand kept to
  0.1 unit); a free left hand stays.
- **The shot's line is not moved.** The shot leaves along the drawn barrel (`shot.aim 2`), so the kick is taken out of the muzzle's
  place and barrel in `sub_822C3778`. Held at the full kick: 7.00 degrees taken out, the line the same to 0.001 degree. An SMG
  burst: 18 rounds with 0 to 6.9 degrees of kick on the drawn gun, every line off by 0.00 `[measured 2026-12-28, n=18]`.
- **The game's own animation DOES move the slide on a shot** `[measured 2026-12-28, n=1 each]`: 1911 1.53, SMG 2.24, assault rifle's
  handle 2.11 units; combat shotgun 0. Ours only fills in up to its own curve (1.6 at frame 2), which matters when the shot is held.
- **PLAY SLOW slows our clock only** (the kick and the slide): a 20-frame shot took 1.8 s at 20 %. The flash runs at full speed.
- **The app:** `TabFire.cs` and `TabKick.cs` were Village's alone; now any game that lists "timings". Self-test 164 of 164.

## Slips of mine, and what they teach

- A build started from Git Bash as `cmd //c build.bat` did nothing and the next step ran on the OLD program, twice today (the port,
  the app). Start it with its full Windows path, and look at the program's time before testing it.
- The bridge serves ONE caller at a time: a script that keeps a connection open makes every other `set` fail in silence.
- `shot.barrel_off` measures the barrel against the controller's UP row: 90 is straight, a kick left in would read 83.
- A hand's place in the world includes the camera's own sway: compare hands against the camera, never in the world.
- The game's log reaches the file seconds late: read it after a pause.
- `dk_try.take_shot()` gave black pictures twice; the simulator's own capture did not.

## NOT established

- How any of it looks and feels in the headset. Nobody has worn b117 to b120.
- The thighs' width: the numbers say the limbs changed (active 4), but Jackie's coat hides the legs; no picture shows it.
- Which way "+" runs on each sphere slider (`spheres.l_x .. r_z`): Tefa's look at the monitor.
- Two faults read in b118's widths, not yet seen live `[inferred-static 2026-12-28]`: a hand at 1.25 puts the grip about 1.7 cm off the
  controller; widths with no hand tracked can wreck the arm for that frame. Cures are in the reader's note
  (`engine-research/2026-12-28-reader-body-lengths-where-from.md`).
