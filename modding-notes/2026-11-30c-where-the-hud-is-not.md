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

## Second run: SDK patch 18 and the draw kinds (port b057, 2026-11-30 23:26-23:31, Tefa's yes) `[measured, n=1]`

- SDK patch 18 works: every draw asks `dk_draw_ndc` (`vr_hud_draws.cpp`); halving every draw kind without a depth
  test from row 0 visibly changed the arms' lighting (lighting passes are among them), nothing broke.
- 160 distinct draw kinds (vertex / pixel shader, VTE_CNTL, DEPTHCONTROL, COLOR_INFO) filled the table before the
  HUD could show: the HUD's kinds may simply be missing from it (the table needs to be bigger).
- **VTE_CNTL: 154 kinds use the normal viewport transform (0x43F); only 6 skip it (0x300), and those look like
  clears and copies** (no pixel shader, or a full-screen one). So the HUD is NOT drawn in screen space: it goes through
  the normal per-draw NDC scale and offset, which patch 18 can change.
- **No HUD element showed at all in VR** in this run: no ammo counter after shooting (pistol drawn from the hip), no
  power icon with the Darkness out (Y); only the scripted caption at the darkening, which came and went without adding
  a new draw kind. What Tefa sees as "the HUD" (which elements, where, when) is the question to ask.

Next: a bigger table, and the kinds drawn LAST in each frame (after the 3D and the post-processing; the swap hook
`dk_sbs_swap_eye` marks the frame's end), taken while a HUD element Tefa names is on screen; then halve those to see.

**Correction from Tefa, same night:** *"i did see the ammo counters and pistol icons on the monitor gameplay"*
`[reported 2026-11-30]`: the HUD WAS drawn during the run; it is on the game's own window (the monitor), but not in
the bridge's picture (the two eye pictures). So the bridge's picture is taken at a point the HUD does not reach, or
the HUD lands only in the window's copy: the next run grabs the game's own window (PrintWindow) beside the bridge
picture, and asks Tefa where the HUD sits in the headset.

## Third run (port b058, 23:35-23:37, Tefa's yes, Tefa watching the monitor) `[measured, n=1]`

- Full-size bridge picture (2560 x 2160 per eye): no HUD in the bottom corners, also with the pistol out.
- The game's own window (PrintWindow, the side-by-side picture squeezed into it): 40 grabs over 2 s while firing 3
  shots: muzzle flash, no ammo counter, no icon. Tefa meanwhile: *"it doesn't show with the gun out, try shooting -
  ah it fades away"* `[reported 2026-11-30]`: he saw it appear after a shot and fade. So the HUD is drawn somewhere a
  person sees and neither of our two grabs does: which window Tefa watched is the open question.
- `hudd.test=3` rows 0-76 of 155 (the first half of the draw kinds) wrecked the world (sky gone, walls split): the
  range test works; the caption had faded before the second half could be tried.
- Code: the table is 2048 rows; `hudd.row_end` and test 3 (a range) added.

## Fourth run (port b058, 23:39-23:43) and Tefa's two screenshots

- Tefa's screenshots (one eye, from the headset side's preview): **the HUD = a pistol icon with the rounds and the
  spare count in each bottom corner (about 12 % and 90 % across, 85 % down), the caption between them, "Objective
  Updated" with a notebook icon at the top** `[reported 2026-11-30, 2 screenshots]`. They come and go by themselves
  (a caption, an objective, maybe a weapon change or a reload).
- Our grabs: emptying the pistol with the game's own reload (`reload.on=0`; it went 7 -> 0 and did NOT swap: the
  held pistol stayed at 0/7) and a switch to the Darkness guns (`holster.want=7`): no HUD caught in the eye picture
  nor the window (`dk_hud_burst.py`).
- Next run: `dk_hud_bisect.py` waits for the darkening caption and halves the draw kinds by halves until the caption's
  kind is found (the HUD's icons are drawn by the same 2D layer).
