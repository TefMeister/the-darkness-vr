# Both eyes from one game step: the eye lag cure that leaves movement alone (2026-11-28, Fable, Build PC, simulator)

Follows `2026-11-28-the-slow-drawing-method-had-come-back.md`. Tefa had worn the freeze (port b036): "the eye thing
does seem to be gone! even though the game is back at Jackie moving at super speeds in segments and the controls
respond in a lot of lag and it is jittery and unplayable". The job: one game moment for both eyes WITHOUT that.

## A test that shows the broken movement with nobody in the headset

`build-scripts/dk_try.py --walk`: after the idle measurement the pretend sticks (VR Bench) walk forward 3 s, back 3 s
and turn right 3 s, and the game's own camera log (`[VP] CAMPOS`, 20 a second, switched on by `DK_CAM_LOG=1`; `=2`
logs every camera build as `[VP] CAMALL`) gives the speeds. Results are appended to `gputrace/walks.txt` in the build
tree. Simulator, 2 x 3, `rtv`, test folder `build-test-b037` `[measured 2026-11-28, n=1 each unless said]`:

| How the second eye is made | Walk forward | Walk back | Turn | Eyes' frames apart |
| --- | --- | --- | --- | --- |
| freeze off (port b035) | 103.5 units/s (n=2: 103.5, 89.6) | 99.7 | 211.9 degrees/s (n=2: 211.9, 211.3) | 3 ms mean (earlier today) |
| the freeze as worn (port b036's rule) | 0.5, in bursts up to 24 | 0.2 | 70, answered after 0.64 s | 0.00 |
| the freeze with the replay (below) | 0.4 and 0.6 (n=2) | 475 in one run, 0.6 in the other | 137, answered 0.27-0.53 s | 0.00 |
| **one game step, drawn twice** | 105 until a wall (see below) | 98.8, 98.5 (n=2) | 211.3, 211.8 (n=2) | 0.00 |

So the simulator reproduces what Tefa wore: with the whole-frame freeze the walk is lost almost completely and comes
in bursts, the turn is slow and late. That is the "super speeds in segments ... a lot of lag ... jittery".
The walks of different rows are not all from the same spot (the level's start point moved between runs, most likely
a checkpoint the walk itself reached `[hypothesis]`); in the one-step runs a wall stands 125 units ahead, so the
forward figure there is the first 1.2 s (105 units/s from the every-0.1-s readings), then sliding along the wall.

## What did not work: making the held clock consistent (the replay)

Hypothesis: the exact freeze hands every reader the first eye's FRAME START, which is earlier than what most readers
got during the first eye's frame, so their clocks step back every pair. Built `DK_FREEZE_REPLAY` (default 1): during a
first eye's frame the values each call site of the clock got are written down in order, and in the second eye's frame
the same site gets the same values in the same order; a site that reads more often carries on at the real pace.
Result: the walk is as broken as before (table). `[disproved 2026-11-28: the stepping-back clock is not the cause, or
not the only one]`. Frame by frame (`CAMALL`): with the freeze off the camera moves every frame; with any whole-frame
freeze it moves only every 30-70 ms and the walk hardly at all. Why exactly was not found and no longer matters.

## What works: the game step once, the draw step twice (`DK_EYES_ONE_STEP=1`)

- The game thread's draw function is `sub_820E2058`: it asks the packet queue for a free packet (`sub_825A3FD8`,
  called from 0x820E21A4), builds the camera (`sub_823F9B00`; `cam_in_packet` = all of them, `cam_outside` = 0),
  fills the packet and hands it in (`sub_825A45A8`, from 0x820E2834) `[inferred-static + measured 2026-11-28]`.
- The game loop does NOT draw every step: the draw function asks for a packet with a waiting time of 0 and skips the
  picture when none is free (`lfd f1` = 0 at 0x820E219C; the retry with 0.5 s is behind a flag bit) `[inferred-static]`.
  So game steps and pictures were never one to one.
- The hook on `sub_820E2058` (`vr_probe_queue.inc`) runs it twice per game step with the same arguments: the first run
  is the first eye on the real clock, every clock read written down; the second run is the other eye, with the
  replay answering every clock read as in the first run. Input, movement and simulation run once per pair on the
  real clock; nothing outside the draw function ever sees a held clock. `DK_FREEZE` is not looked at in this mode.
- The second run's request for a packet is given a waiting time of 0.25 s (the acquire hook sets `f1`), otherwise the
  second eye was skipped 42,439 times of 42,821 `[measured, the first try]`. After: `no_second=0` of 11,707 pairs.
- A lost run cannot swap the eyes: before the first run the game sequence number is made even (`realigned`, 1 a run).
- New log line `[VP] REPLAY on= same= more_reads= unseen= sites_max= | one_step= steps= no_first= no_second=
  realigned=` every 300 swaps.

Measured, simulator `[measured 2026-11-28, n=3 runs]`: 180.0 game frames = 90.0 eye pairs a second (the simulator's
cap), the eyes' frame starts 0.00 ms apart (mean and max), 11 call sites replayed, 6 log errors (the usual number).
The left eye's picture from the simulator shows the world, the light and both arms as before; the simulator's stereo
check passes (-17 px) `[measured, n=1]`. The right eye's picture was not looked at by itself (the preview holds the
left eye only).

## The BeG0nE recorders are in (`vr_begone.cpp`, new)

Copies of the plugin's `jitterlog.h` and `ghosthand.h` in `src/begone/`. They start at the first head sample of a
headset session (a flat run writes nothing) and stop when the game ends; `DK_BEGONE=0` switches them off. The place
is named `openxr-sim` when `XR_RUNTIME_JSON` names the simulator, else `openxr-headset`.
- Camera jitter: the head sample (`vr_xr_head.cpp`), the game camera of each first eye (the camera hook), one line
  per controller read, a present line per pair (the second eye's swap).
- Ghost hand: `real` = the controller's point in world units (what `vr_hand_ik.cpp` asks the hand solver for),
  `game` = the position row of the solver's hand matrix at `sub_821EE4E0` `[hypothesis: that row is the solved grip
  position; not checked against a picture]`.
First run: a 1.0 MB jitter file and a 0.7 MB ghost hand file for one 2.5 minute simulator run; the jitter checker
reads the file ("the head hardly turned", which is true on the simulator) `[measured, n=1]`. NOT seen yet: the rider
filing them as reports for the-darkness-vr (`begone.py report ... --game the-darkness-vr` said none a few minutes
after the run).

## Port b037 (saved build b038)

`C:/NonSteam/the-darkness/build-home-xr-b037` = port b035 + the new exe (7e6d86d53c43141d...) + `DK_EYES_ONE_STEP = "1"`
in the three start scripts. The Desktop icon starts it. Back to port b035: its own folder's script, or the switch to 0.
Port b036 (the freeze) stays in `build-held-xr-b036`. Not worn.

## NOT established

- Anything in the headset. To hear from Tefa: is the eye lag gone as with port b036; does walking, turning and
  shooting feel as in port b035; is anything in ONE eye only (the HUD, the weapon icons, muzzle flashes, blood,
  sparks, subtitles: anything the game queues once per game step would be drawn by the first run and missing in the
  second); the frame rate in the busy places.
- The game's animation and effects at 72 pairs: the game now steps once per pair instead of once per eye.
- Why a whole-frame freeze loses the walk.

## Things that went wrong on the way

- The compiler on this PC changed while this session was building (the full scan's installs were still running; its
  own "no full scan is running" answer came before they ended). A CMake re-run then failed on the SDK's precompiled
  headers ("built from a different branch"); the SDK's *.pch in the port's build tree were cleared and it built
  (520 steps). The generated code's own precompiled header (`darknessrecomp_recomp`, 2026-11-10) is still from the
  older compiler: the next change that recompiles generated code will need it cleared (`home_stale_pch.bat`).
- `dk_try.py --shot` gave pure black pictures (every pixel 0) in three runs, the freeze-off one too: the window grab,
  not the game. The simulator's own picture (`capture_screenshot`) worked. Not looked into.

## Port b038: the game's own up / down kept level (the same evening, Tefa: "lift")

Two of Tefa's points of the morning in one change: "the beginning still needs the right stick up" (DRK-001: the
opening, Jackie looking down, must end by itself) and "camera must only take control of left and right, never up or
down camera movement, as up and down cause the worst nausea" (DRK-010). Both only in a level with `ctl.no_pitch` on.

- **`ctl.level` (`DK_VR_LEVEL`, default 1), `vr_bridge.cpp`**: the camera hook tells the pad code the GAME camera's
  pitch (the forward row's third number, before the head turns it; the world's up is its third axis). The right
  stick's up / down, which the player's stick does not reach in a level, gets a push of ours toward level: nothing
  within 1 degree, 0.3 to 0.8 of the stick up to 20 degrees off, 0.8 beyond. Stick up = pitch up (`ctl.level_sign`
  flips it live).
- **`ctl.flat_view` (`DK_VR_FLAT_VIEW`, default 1), the camera hook**: the drawn rows are rebuilt level (forward
  flattened, down straight down, right from their cross product with the game's own handedness kept for the
  stencil's winding test) before the head turns them. A camera the stick cannot move can no longer tilt the view.
  Skipped when the game looks nearly straight up or down (flat part under 0.2).
- New bridge readings: `ctl.game_pitch`, `ctl.level_stick`. New file `vr_ctl.h`.

Tested on the simulator through the bridge `[measured 2026-11-28, n=1]`: with both switches off the bridge's pad
pushed the game's view to 72 degrees up (forward row 0.31 0.95 up). `ctl.no_pitch=1`: the drawn forward row went
level at once (-0.107 0.994 0.000) while the game still looked 72 degrees up. `ctl.level=1`: the game's pitch went
71.95 -> 1.84 -> 0.91 degrees within about two seconds and the push stopped (inside the 1 degree band).
Walk test with it on: back 96.3 units/s, turn 213.1 degrees/s, 90.0 pairs, eyes 0.00 ms apart: unchanged.

**Port b038** (saved build b039) = `build-home-xr-b038` = port b037 + the new exe (ee5f53e8d54dfe6c...) + the two
switches written into the start scripts. The Desktop icon starts it.

NOT established: the opening itself (it needs NEW GAME, which asks to delete the saves, so it was not started on the
simulator): whether the looking-down pose there is the game camera's pitch that the stick moves, as the prompt
says, is `[hypothesis]` until Tefa starts a new game. What the flat view does in the car ride and in scripted
moments (a fall, a death) is not seen. Shots go where the GAME's camera looks: now always eye level.

A test spoiled on the way: a second `dk_try.py` run started while the first one's script was still ending; the
first one's exit switched VR Bench off under the second, which never reached the level. One at a time.

## Port b039: the hands follow the controllers only in the player's own view (DRK-002, the same evening)

Tefa, port b036 worn: in the talk view with Frankie "i could move hands of Jackie ... when camera was close to him,
Frankie's when camera was close to him, and both moved when camera was close to both". The pick went by nearness and
kind (the player's ClientData vtable), and in that view the others pass both.

- Measured in the player's own view (simulator, the street) `[measured 2026-11-28, n=2 runs]`: the player's two IK
  objects' shoulders are 42.7 units from the camera = 41.5 BELOW it and 10.2 away on the ground plan (9.7 behind, 3.2
  to the side). The five other characters in the street (660-907 units away) have their shoulders 1.8 to 6.7 units
  ABOVE the camera's height. So an outside camera at about head height sees shoulders near its own height, and the
  player's own view has them straight below.
- The rule (`vr_hand_ik.cpp`, `ik.own_view`, default 1): an object is picked or fed only when its shoulders are at
  most `ik.own_flat` (25) units away on the ground plan AND at least `ik.own_drop` (20) below the camera, in the
  world's axes (up is the third), so it does not depend on where the head looks. Refusals are counted
  (`ik.own_refused`) and logged with their numbers (`[IK] own view: ...`, at most one per 4,000 calls), so a wear's
  log says what the talk view and the car ride look like. `ik.dist` now shows plan and below for every object.
- Simulator `[measured 2026-11-28, n=1]`: fed with the head level and with it 65 degrees down and 40 to the side;
  with `ik.own_flat=5` the player was refused (`ik.player=0`, `ik.set` stood still, refusals counted), back at 25 fed
  again.

**Port b039** (saved build b040) = port b038 + the new exe (97d72665b5093822...). The Desktop icon starts it.

NOT established: the talk view itself (not reached on the simulator), so that Frankie's and Jackie's hands stay still
there is `[hypothesis]` from the numbers above. The opening car ride: on 2026-11-12 the camera was 53-70 units from
Jackie there; if that is not straight above his shoulders the hands are no longer fed in the car, and the log line
will say with what numbers. Jackie's hands "crossed" in cutscenes: they are no longer driven there at all, which
should end it; not seen.

The BeG0nE rider did file the recordings (it needed a few minutes): Camera Jitter and Ghost Hand reports exist for
three simulator runs. The first Ghost Hand lines: "the game's left hand trails the controller by 7 frames (77.9 ms)",
both hands, and "a controller jumped 230 / 652 times" (the pretend controllers; and the `game` point's meaning is
still `[hypothesis]`). The 78 ms is worth a look: the hand IK's blend time is 0.25 (`ik.time`).

## Port b039 worn (2026-11-28 ~18:05): the eye lag is gone; the hands rule was too tight standing up

Tefa, verbatim (mod-ideas `inbox/2026-11-28-darkness-vr-test-port-b039.md`): "so far - eye lag gone! ... during a
cutscene and car ride i had no control over my hands ... when standing up, motion controls stop working, when
crouched they work, weird bug. about the hud - i can just about see it in the furthest corner on the view. and
framerate feels pretty good ... framerate still not great in more demanding areas though. Frankie part not done"
`[reported 2026-11-28, headset, n=1]`.

- **Both eyes from one game step cures the eye lag with movement intact** `[verified-live 2026-11-28, headset, n=1 wear]`.
- **The hands stopped standing up: my limit.** His run's log (`build-home-xr-b039/logs`, 81 refusal lines, 559,395
  refusals): standing in his level the player's shoulders are 45.2 units from the camera = **35.0 on the ground plan,
  28.6 below** (the simulator's street measured 10.2 and 41.5: another level, guns out, another posture); crouched
  they pass. The limit of 25 on the ground plan refused him. Set live through the bridge while he played:
  `ik.own_flat=45` (the player was picked again at once). The source default must become 45 with the next build.
- **The car ride / cutscene** `[measured, the same log, n=37 lines]`: 24.5 units = 23.5 on the ground plan, 6.7 below:
  refused by the "at least 20 below" half, as feared. Tefa: fine with the right stick if it counts as a cutscene,
  "would be nice to have it" for the shotgun. Not changed: an outside camera at head height looks the same until
  the talk view's numbers are known.
- The HUD sits in the furthest corner of the view (the wide view pushes it out): the HUD / room screen row.
- Frame rate "pretty good", still not in the demanding areas. The talk with Frankie: not reached.
- Next by Tefa's word: "need to fix others stuff first, mainly aiming".

## Port b040, and where the game keeps the player's view angles (2026-11-28 ~18:30, simulator)

**Port b040** (saved build b041) = port b039 + the new exe (3132d103c55096ff...) with `ik.own_flat` 45 as the
default. Simulator: the player picked, 0 refusals `[measured, n=1]`. The Desktop icon starts it.

**Aiming, the groundwork.** Shots go where the GAME's camera looks, and the head's turn and the hands are not part of
that, so to make shots follow the gun the game's own view angles must be written. Found from outside with the new
`dev-archive/tools/dk_anglefind.py` (snap at one pitch, narrow at two more; pitch read from `[VP] CAMPOS` with
`ctl.no_pitch=0 ctl.level=0 ctl.flat_view=0` and the bridge's pad on the right stick)
`[measured 2026-11-28, n=1 run, 3 angles: 40.26, -1.17, -38.10 degrees]`:
- The angles are stored in **turns** (degrees / 360), 32-bit floats, as a triple **(0, pitch, yaw)**: pitch up is
  positive; yaw in turns = (270 degrees + atan2(forward x, forward y)) / 360 (0.5270 when the forward row was
  -0.986 0.169).
- 30 places followed the pitch: **5 blocks of the same shape**, at guest 0xBA4FBEA8, 0xBA5310F8, 0xBA607F98,
  0xBA61C668, 0xBA7666D8 in that run (heap, will differ per run; each is mirrored at 0xDA.. and 0xFA..), each with
  the pitch at +0x0, +0xC, +0x36C, +0x374, +0x434, +0x438 and the yaw 4 bytes after the first four of those. One
  more copy on a stack (0xFF8B6E54).
- NOT known: which of the five blocks is the one the game reads back (the others are probably copies made each
  step), what object they sit in, and who writes them. Next: a test-only bridge command that writes a float at a
  guest address (`poke`), write the pitch into each block in turn and see which moves `[VP] CAMPOS`; then find
  the block from the player's ClientData (the hand IK hook has it: IK object - 4384) so it is found by itself.
  Then: game yaw and pitch = the right hand's gun direction while the drawn view stays body + head.
- `dk_memfind.py` now only runs its command line when started by itself (it ran on import).

## Aiming by the gun: what was found, and why it is NOT in a port yet (2026-11-28 evening, simulator)

Tefa, port b039 worn: "need to fix others stuff first, mainly aiming". Shots go where the GAME's view angles point;
the head's turn and the hands are not part of them. The plan: write the right controller's direction into the game's
view angles, turn the drawn view back by the difference, turn the left stick by it too.

**Found** `[measured 2026-11-28, simulator, unless said]`:
- The view angles live in a character's client record, in turns: +1032 / +1036 pitch / yaw the view is drawn with,
  +1044 / +1048 the pitch / yaw the step works on, +2108 +2112 / +2096 +2100 the last two steps' pitch / yaw (blended
  at the step's start, both stored at its end) `[inferred-static from sub_82125EA8 + measured]`. The hand IK's
  ClientData (IK object - 4384) is such a record: its +0x408 / +0x40C were the pitch / yaw in three runs.
- `sub_82125EA8(r3, r4 = record, r5; f1)` is the step that turns the sticks into the angles. `sub_82126568` is the
  aim assist (it writes +1048 and +1036 together, with 0.2 strength, inside 384 / 768 units).
- **The step runs for EVERY character**, not only the player: in one street, records of the player's kind (vtable
  0x82061FE0) AND of everyone else's (0x82064FD0). Of the player's kind there were five records at once; four are
  called with r3's vtable 0x82073750 and r5 = 0xCFFFD250, ONE with r3's vtable **0x82062030** and r5 = 0xD2B05920
  (the r5 the other characters' steps have too). So one is the real one and four are copies (prediction or the
  client side) `[hypothesis on measured, n=1 run]`.
- A stick turn to the right makes the yaw GROW (0.527 -> 0.859).
- Writing a fixed yaw into ALL records after every step turned the drawn view exactly (0.60 turns -> forward row
  at -54.0 degrees; yaw in turns = (270 + atan2(fwd x, fwd y)) / 360) `[measured, n=1]`. Writing one field, or the
  ClientData's fields alone from the camera hook, did nothing: they are overwritten each step.

**Tried and not working** (source: `vr_bridge.cpp`, the hook on `sub_82125EA8`; `aim.gun`, default 0):
1. Per-record bookkeeping in a table of 4: the table thrashed (32+ records), the offset folded into the body, the
   view spun.
2. One shared offset, "the step's result carries what was written": spun, because the gun's direction was being
   written into every character's record.
3. Limited by hand to the one record with r3's vtable 0x82062030 (`aim.only`): with the controller straight it was
   stable (offset 0); with the controller 30 degrees right the record's yaw read back UNCHANGED each step (0.52697,
   so its yaw is set from somewhere else before or in the step and what is written into +1048 does not carry), the
   drawn view turned 30 degrees the wrong way (it was turned back for an offset the drawn record never had), and
   the pitch DID carry (read back exactly 10 / 360), so the two angles behave differently.

**So, open:** where the real player's yaw comes from at the start of its step (the +2096 / +2100 pair was written
too; look at the record's owner r3, vtable 0x82062030, and at what the step copies in at its top), which record the
camera and which the shot take their angles from, and whether writing the copies (vtable 0x82073750 callers) is
what moved the camera in the all-records test. Next sitting: trace one step of the real record field by field
(before / after), then a shot (where the bullet decal lands against the two angles). `MODEL: FABLE`.

**State of the source:** the hook, the bridge test variables (`aim.*`), the test commands `peekf` / `pokef` /
`holdf` (only with `DK_BRIDGE_POKE=1`) and the camera hook's turn-back are in the tree and compile; with `aim.gun=0`
(the default) nothing is written and the turn-back is 0. NOT in any port: port b040 has none of it.

Also from this sitting:
- `dk_sim_drive.py` now starts a watcher that hands the front window back whenever the game takes it, the game
  staying on the screen (Tefa: "do it in the background, with the game window still visible but not in focus", as
  with RE8; the watcher is visceral-re8-vr's `bgaway.py watch <exe> <s> --on-screen`). `DK_DRIVE_FRONT=1` = off.
- The test runs load the newest save, which is Tefa's own progress now.

## Aiming by the gun, fourth design: it holds on the simulator; port b041 (2026-11-28 night)

What the tries above were missing, measured with two traces (`aim.who`, `aim.trace`):
- The record that is called with r3's vtable 0x82062030 does not keep what is written into it by itself: the game
  copies the angles INTO it from another of the player's records between steps. So right after the gun's yaw changes
  it comes back once or twice with the value written BEFORE (measured: after a jump of 0.083 turns, twice the old
  value, and the body's bookkeeping moved by -0.083 each time; that was the "body jumps when the gun moves").
- All five records of the player's kind must be written, none of anybody else's (the vtable test on the record).

The design that holds (`vr_bridge.cpp`, the hook on `sub_82125EA8`; `aim.gun`, `DK_VR_AIM_GUN`):
1. The mod keeps the BODY's yaw itself (`aim.body`). It starts as the game's. From then on it moves only by what one
   record's step adds on top of a value that was written lately (the nearest of the last 16 written yaws, which
   covers the delayed copies): the stick's turn, a scripted turn.
2. That record is found by a probe: body + 0.05 turns is written into all of them for a moment; the first whose next
   step starts from it is the one (`aim.desig`; found once per run so far, and it IS the 0x82062030 one). Looked for
   again when it has not been stepped for a second (a new level).
3. While the gun aims (a direction from the hand hook not older than 0.2 s, in a level) every record of the player's
   kind gets the gun's yaw and pitch after its step (+1036 +1048 +2096 +2100, +1032 +1044 +2108 +2112); when it
   stops, each gets the body's yaw back once. The level push rests meanwhile.
4. The camera hook turns the drawn view to the body's yaw whatever yaw the game drew with, so it does not matter
   which record the camera took; the left stick is turned by gun minus body.
5. The gun's direction is the right controller's forward in the world (`ControllerAxes`' third row in
   `vr_hand_ik.cpp`, the player's right hand only), plus `aim.trim_yaw` / `aim.trim_pitch` degrees.

Simulator `[measured 2026-11-28, n=1 run]`: the controller jumped 0, 30, 0, -40, 25, 0 degrees: the drawn forward
row stayed -0.98571 0.16845 (0.0001 degrees of change); the body's yaw 0.52697 -> 0.526944 after all of it; with the
controller 25 right and 15 down the game's own angles read back 0.0694 turns right of the body and -0.0417 turns
(25.0 and -15.0 degrees). A stick turn turned the body (0.527 -> 0.2556 turns) and the view with it; DURING the turn
the gun's offset read 17 degrees instead of 25 (the gun's direction is taken from the last drawn view, about 38 ms
late at 212 degrees a second) and was 25 again when the turn stopped. Walking forward with the gun 25 right went
within 10 degrees of the view's forward, back with the gun 30 left within 5 (a wall was near; not a clean number).

**Port b041** (saved build b042) = port b040 + the new exe (8a1b7be924ed142c...) + `DK_VR_AIM_GUN = "1"` and the two
trims (0) in the start scripts. The Desktop icon starts it. Off: `aim.gun=0`, or port b040's own script.

NOT established:
- **That shots follow these angles.** The view does; a shot was not fired. `[hypothesis]` until Tefa shoots.
- The controller's forward against the gun's barrel in the hand: the trims are 0. Tefa's "aim a little right" may be
  exactly this; the two numbers are live (`aim.trim_yaw`, `aim.trim_pitch`).
- The game's own crosshair and aim assist with the angles off the view's centre; both hands' guns (the left gun
  fires along the same angles); what the game does with the body's facing (does Jackie's body turn with the gun?).
- Cutscenes, the car ride, the talk view: there the hands are not fed, so the gun does not aim and the records get
  the body's yaw back; not seen.
- The test commands (`peekf` / `pokef` / `holdf`) are in the exe but only answer with `DK_BRIDGE_POKE=1`, which no
  start script sets. Leftovers of the first three designs (unused variables and bridge readings in `vr_bridge.cpp`)
  are still in the file: tidy next sitting.

## Port b041 worn: the picture spun; the fifth design, port b042 (2026-11-28 ~19:30-20:00)

Tefa, verbatim (mod-ideas `inbox/2026-11-28-darkness-vr-test-port-b041.md`): "the picture spins like crazy when i move
right, but the short window i could aim, i think the gun was better and a little to the right, but really not sure as
the spinning is super buggy" `[reported 2026-11-28, headset, n=1]`. Aiming was switched off live in his game
(`aim.gun=0`). In his run the probe had picked a client copy (caller vtable 0x82073750), not the simulator's record.

Measured after it, simulator, a stick turn with every call of the step traced (`aim.who`, 411 calls of the player's
five records) `[measured 2026-11-28, n=1]`:
- **The step adds nothing to the yaw**: after minus before (+1048) summed to 0.0000-0.0005 turns per record over a
  turn of 0.035 turns. The stick's turn is already in +1048 when the step is called; another function puts it there.
- **The same record is stepped again and again from older states**: 0.5462 (f1 0) -> 0.5478 (f1 0.23) -> 0.5492
  (f1 0.95) -> back to 0.5462 -> ... The game re-plays its last inputs on top of an older state every frame
  (prediction). Anything written into the KEPT angles lands in some of those states and not in others, which is what
  the fourth design's bookkeeping could never follow once the hands (always moving) and the stick moved together.

**Fifth design (`aim.mode=0`, the default now):** nothing the game carries on is written. Only the step's OUTPUT, the
pitch / yaw the view is made with (+1032 / +1036, which the step writes afresh at every call), is replaced by the
gun's after each call of a record of the player's kind. The body's yaw is what the step left in +1048, read, never
kept. No probe, no history, nothing that can run away. `aim.mode=1` is the fourth design, kept for comparison.
Simulator `[measured 2026-11-28, n=1 run]`: the controller at 0 / 30 / -40 / 25 degrees: the drawn forward row did
not change; the game DREW with the gun's angles exactly (`aim.cam_off` 0.0694445 turns = 25.0 degrees = `aim.rel`;
pitch -15.0); the kept angles untouched (+1048 0.52697 throughout). A stick turn of 59.3 degrees with the gun 25
degrees off, every camera build logged: 77 steps of 0.19-1.38 degrees, none backward, the second eye of every pair
at the first eye's angle (0.0000-0.0005 degrees).

**Port b042** (saved build b043) = port b041 + the new exe (see the builds list). The Desktop icon starts it.

NOT established: a shot (does the shot take the output angles the camera takes? `[hypothesis]`); the trims (0);
everything in the headset. Leftovers of designs one to four are still in `vr_bridge.cpp` (tidy next sitting).

## Port b042 worn: turning the game's view angles turns Jackie's whole body; the approach is a dead end (2026-11-28 ~20:10)

Tefa, verbatim (mod-ideas `inbox/2026-11-28-darkness-vr-test-port-b042.md`): "game still on, Jackies body is visible
and right motion stick, just moving it causes havoc. less than before, but still picture jitters around and cannot
test aiming" `[reported 2026-11-28, headset, n=1]`. Aiming switched off live (`aim.gun=0`).

What it means `[inferred from his report + the design; not measured]`: the angles the view is made with are also the
angles the first-person BODY is posed with. With the gun's angles in them the body (and the camera's place on it,
and the arms the hand IK works from) turns with every movement of the right controller while the drawn view is
turned back: so the body comes into view and the picture shifts with the hand. The simulator did not show it
because its controller stands still between jumps and nobody looked at the picture for the body.
`[disproved 2026-11-28: "write the gun's direction into the player's view angles" as a way to aim, designs 1-5]`.

**Do not repeat:** any design that changes the player's view angles (+1032 / +1036 / +1044 / +1048 of the client
record) to aim. The view angles must stay the body's.

**Next (MODEL: FABLE, a fresh session):** aim the SHOT, not the view. Find where a shot's start and direction are
taken (the fire path: from the weapon's fire call to the trace / projectile spawn; candidates are readers of the
record's +1032 / +1036 or of the camera matrix outside the draw step), and replace the direction there with the right
controller's (and the left controller's for the left gun), leaving everything else alone. The gun's direction in
the world is already available (`dkctl::NoteGunDir`, from `vr_hand_ik.cpp`). Port b042's aiming stays in the exe
behind `aim.gun`; the next build must set it to 0 in the start scripts.
