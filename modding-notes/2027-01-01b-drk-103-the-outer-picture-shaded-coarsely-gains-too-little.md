# The outer part of the picture shaded more coarsely: it works, and it gains too little (DRK-103, test copy b155)

/pd then a run on the pretend headset, Fable 5.2, session alone, 2027-01-01 about 07:25 to 07:50. Nobody wore anything; b153 is
still what the Desktop icon starts. The switch is built, it is OFF, and it stays off.

## The answer, short

**Shading the outer part of each eye's picture once per 2 x 2 pixels takes about 6 % off the graphics card's work in the
Chinatown street. The bar was a sixth (17 %). Even the whole picture at one shader run per 16 pixels, which nobody would play,
takes off only about 13 %.** So there is no row for Tefa's eyes from this job.

What it taught is worth more than the switch: **in the street the card's time is not the lighting's arithmetic, it is filling
the pixels** (depth tests, blending, and writing a 2560 x 2160 picture about fifteen lights deep). A smaller inner picture cuts
that; a coarser shading rate does not, because depth and coverage stay at full size by design.

## What was built (step 1, no game)

- **SDK patch 27**, `dev-archive/sdk-patches/27-outer-picture-shaded-coarsely/` (README, `apply.py` with `--undo`,
  `dk_foveate.h`, `dk_foveate_test.cpp`): Direct3D 12 variable rate shading, tier 2. The card is asked once whether it can
  (feature OPTIONS6) and how big its tiles are; the fifth command-list interface is asked for; one new command in the deferred
  command list; one rate picture per shape, made when first needed, at most 8 kept. Set for a draw only when the game program
  marked it as the scene's, it writes colour, and it goes to the whole eye picture; taken off before anything the layer draws
  by itself and at the end of every command list.
- **The game program's half** (`port-project/src/vr_layer.cpp`, `vr_hud_draws.cpp`): `layer.foveate` (0; `DK_FOVEATE=1` starts
  with it on), `layer.fov_cx`, `fov_cy`, `fov_r1`, `fov_r2`, `fov_ring`, `fov_outer`; `dk_draw_ndc` answers with bit 1 for a
  draw of the scene (in a level, up to and with the frame's last post draw: the HUD, menus and films never).
- Number test of the game-free part: 74 of 74 `[verified-numerically 2027-01-01]`; its ground truth measures every pixel of
  every tile by itself, three tile sizes, a middle off to one side.
- The drawing layer and the game program build, errorlevel 0 `[compile-verified 2027-01-01]`. Test copy
  `C:\NonSteam\the-darkness\build-test-b155` (`rexgpu-xenos.dll` ed34e65c35e2, `darknessrecomp.exe` 0194a4d5a551), saved as
  `DRK-103/v0.1.0-b093`, not installed.
- Read in Direct3D's own documentation before writing the calls (the DirectX specs' "Variable Rate Shading" page, and
  `d3d12.h` of the Windows SDK for the names): a rate picture is ignored unless the second combiner is set to "override"; a
  pixel shader that writes its own depth is shaded fully whatever the picture says; a picture smaller than the target means
  full rate beyond it. All three are in the patch's README.

## The run (step 2) `[measured 2027-01-01, simulator, rtv, DK_MONO=1, NY1_Chinatown, one start]`

The card says yes: `foveate: the card can (tier 2, tile 16, the rates beyond 2x2 too)`. With the switch on every scene draw
used the rate picture (10.5 million draws in one stretch, the picture set or taken off about 54 times a frame, 2 pictures
made). With everything at 4 x 4 the picture from the pretend headset is visibly smeared: the rate reaches the card.

Readings at one spot with the same draws in every one of them (1,702 draws a frame; 8 fully stamped frames each, the rate
read between recordings), in the order they were taken:

| way | eye pairs a second | lit passes, ms | the glow's four draws, ms | shadow passes, ms |
| --- | --- | --- | --- | --- |
| everything at 4 x 4 (shading work 6 %) | 88.7, 89.2, 87.5 | 2.40 | 0.96 | 0.77 |
| off | 80.7, 80.5, 80.7 | 3.15 | 0.94 | 0.73 |
| the default ring (full to 0.75, 2 x 2 beyond; shading work 44 %) | 86.1, 85.9, 85.6 | 2.80 | 0.85 | 0.66 |
| off | 79.6, 80.7, 79.8 | 3.05 | 0.98 | 0.66 |

At an earlier, heavier spot (2,592 draws): off 4.21 / 0.94, everything at 4 x 4 3.88 / 0.82.

- The lit passes: the default ring takes 0.3 ms off 3.1 (10 %); everything at 4 x 4 takes 0.7 (23 %) at this spot and 0.3
  (8 %) at the heavier one. So at most a quarter of a lit pass is shading; the rest stays whatever the rate.
- The glow's four full-screen draws do not get cheaper in any clear way (0.94, 0.98 off; 0.85 ring; 0.96 everything at 4 x 4):
  a full-screen draw there costs what writing the picture costs.
- The shadow passes do not change, as they should not (0.66 to 0.77 in no order that follows the switch).
- Against the card's work (about 5.5 ms an eye at this spot, 6.2 at the first window's): the default ring saves about
  0.35 ms = 6 %, everything at 4 x 4 about 0.7 ms = 13 %. **Under a sixth in every shape.**
- The rate did rise at this spot, 80 to 86 eye pairs a second with the default ring (n=1 pair of readings each way). At the
  first spot of the run (2,321 draws) the readings with the ring on were 74.7, 74.0, 69.8 against 71.2 off: nothing to tell
  apart from the place's own swing.

The pictures were not compared by number: the player's place changed by itself twice during the run (draw counts 2,321, then
2,592, then 1,702), and the only picture source that worked is a 898 x 421 capture. The look was not the question once the
gain fell short.

## Step 3: the decision

Under a sixth: **the switch stays off, no row for Tefa, no ship-test line to wear.** `layer.foveate` stays in the port for
anyone who wants to look (it costs nothing while off). b153 is still installed.

## What follows from it (a proposal, not built)

The card's time in the street follows the NUMBER OF PIXELS FILLED, not the shading. Two things cut pixels filled:

1. The inner picture at 2 x 2 instead of 2 x 3 (the first note's way 1): a third fewer pixels, softer everywhere. Tefa's call.
2. **Not drawing the pixels the headset never shows** (new, on the board as its own row). The port builds each eye's picture
   the same to both sides of straight ahead, wide enough for BOTH eyes together (`rex_xr_headset_tangents` takes the larger of
   the two eyes' angles on each side, `xr_output.cpp` about line 754 `[inferred-static 2027-01-01]`). A real headset's eye sees
   less toward the nose than outward, so a strip on the nose side of each eye's picture is drawn and never shown, and so are
   the corners the lenses cut off. A scissor rectangle per eye (the strip) costs a few lines in the drawing layer and leaves
   what is seen exactly the same. How much it is on the Quest 3 is not known yet: the pretend headset's eyes are symmetric
   (tangent 1.235 each way), so it can only be measured there by making the rectangle by hand. To read first: the two eyes'
   angles in a worn run's log, or the headset's view configuration.

## Not established

- One start, one level, standing still, and two spots that the run did not choose. A fight or another street may differ.
- Why the player's place changed between readings (the stick was let go; nothing was pressed). Readings are only compared
  where the draw count is the same.
- The shape is a circle in the GAME's pixels. On the pretend headset the picture is 1280 x 720 pixels over a view that is as
  tall as it is wide (`view.tan_x` = `view.tan_y` = 1.2349), so in the view the full middle is an upright oval, narrower than
  it is tall. If the switch is ever used for real, the shape should be made in the view's tangents, not in pixels.
- The real headset: not run. Nothing here needs it.
- What would show that the measurement, not the idea, is wrong: the lit passes dropping far more with the ledger off than
  with it on (the ledger hashes every draw's constants and could hide a saving). The rate between recordings says no: 80 to
  88.5 at one sixteenth of the shading is the same 10 % the stamps show.

## Traps

- `dk_try.take_shot` grabs the pretend headset's preview window on this build and the picture is black. Use the simulator's
  own capture.
- After the walk into the street the player's place can change by itself: note the draw count of every reading.
- `livecheck.py wait-ready` has no "ready" line for this game; wait on `dk_place.py`'s own "level: live".

Kept: the eight fully stamped ledgers and the log's own lines in `dev-archive/recon/2027-01-01-foveate/` (our own numbers, no
game content). New tools: `build-scripts/dk_foveate_run.py` (one way measured), `dk_street.py` (the walk into the street).
