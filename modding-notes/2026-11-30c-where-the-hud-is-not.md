# Where the HUD is NOT drawn (2026-11-30 late, Opus, simulator, port b056 test copy) `[ID DRK-020]`

Tefa: *"can you please get hud to center and then not follow head without any lag, rather stay put up and down and
only move left and right when the headset moves more than 30 degrees each way - then smoothly but quickly hop to the
position of the headset and when it locks to the new position, then move again only when head is moved past 30
degrees left or right"*; Fable not available for a few days: *"please use opus"*. Run with Tefa's yes ("1 yes please").

## The probe (`vr_hud_probe.cpp`, in port b056, off by default)

After the pre-draw commit `sub_82249488` (which, through `sub_82248A78`, writes c0-c3 = transpose(M') x P for the
next draw, dossier 6e): the distinct c0-c3 sets met in a level (`hud.probe`, `hud.dump`), and tests that halve
the flat ones (`hud.test=1`, c3 = 0 0 0 1) or one set (`hud.test=2`, `hud.key`).

## Seen `[measured 2026-11-30, simulator, NY3_Mansion, 2 runs]`

- **No flat c0-c3 set at all in a level**: `hud.flat_draws` stayed 0 over millions of commits, also while the caption
  "the sun shall fall into darkness." was on screen (bridge picture). 11 distinct sets, all perspective (c3 = a
  (0 0 1 0)-like row): the world view (near 1.80) in five turns, its widened twin, and one with near 4.01 that was
  not in use when tested.
- The pistols' ammo counter did not show in either run (the Mansion's beach opening); the caption did.
- Static: the GUI's rectangle routine `sub_82347838` rounds the rectangle to whole pixels, builds its four corners
  in PIXELS with z = 0, and hands them to the shared writer `sub_82298340` with an IDENTITY matrix (the constant at
  0x82A47230..0x82A4726F) `[inferred-static 2026-11-30]`.

## What it means

The HUD (and the captions) never reach the shader through c0-c3 as a flat projection: with an identity matrix and
corners in pixels, the step from pixels to the screen happens somewhere else: in the shared writer, in the render
list's own execution, or in the 2D shader with its own constants `[hypothesis: which one is not known]`. That is
also why the shrink of 2026-11-10 never met it.

## Next (not started)

1. Follow `sub_82298340` (the shared 2D writer) to where the pixel corners become screen positions, or find the 2D
   shader's own constants (the dirty-mask probe of `vr_skin_probe.cpp` can show which constants a 2D draw sets).
2. Or, independent of how the game computes them: change the SCREEN RECTANGLE (the viewport) the HUD draws are put
   through, for the HUD draws only; that moves and shrinks anything, whatever made its positions. Needs the draws
   told apart (their order in the frame, SDK patch 16's pass markers).
3. Then the panel itself (pure logic, simple): centred, pitch fixed, yaw kept in the room, a quick eased hop after
   the head past 30 degrees, shifted per eye by that eye's own head sample (no lag).
