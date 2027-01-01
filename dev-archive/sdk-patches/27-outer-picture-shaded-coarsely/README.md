# SDK patch 27: the outer part of the eye's picture shaded more coarsely (2027-01-01, DRK-103)

Direct3D 12 variable rate shading, tier 2. A small "rate picture" (one byte for every tile of the render target; the card
names the tile's size) tells the card how many pixels share one run of the pixel shader. The middle of each eye's picture
stays full; a ring round it and the part beyond get coarser rates. Depth and coverage stay at full size, so shapes and edges
keep their sharpness; only the lighting's detail gets coarser toward the edge.

**Off unless the game program asks.** With the switch off nothing is made and no command is added (one test per draw, one
per submission).

- `dk_foveate.h` -> `include/rex/graphics/` (no graphics API, no game): which tile gets which rate, which draws may use the
  rate picture, the game program's numbers made safe.
- `dk_foveate_test.cpp` -> `tests/` (number test, 74 checks; from the SDK root, after `apply.py`:
  `clang++ -std=c++20 -O2 -Iinclude tests/dk_foveate_test.cpp`). Its ground truth is made another way than the header's
  answer: every pixel of every tile is measured by itself, for three tile sizes and a middle off to one side.
- `apply.py <sdk root>` (`--undo` takes the edits out): 14 edits in the deferred command list (one new command, played through
  the fifth command-list interface) and the Direct3D 12 `command_processor.h/.cpp`. Stops without writing if a block is not
  found exactly once. Applies on v0.10.0 + patches 04 to 26.

## How it is switched (the game program's half: `port-project/src/vr_layer.cpp`, `vr_hud_draws.cpp`)

- `dk_layer_switches` bit 4 (16) = on. Live value `layer.foveate` (0 by default; `DK_FOVEATE=1` starts with it on).
- `dk_layer_foveate(float* v, uint32_t n)`, asked once per submission while the bit is set: the middle (`layer.fov_cx`,
  `layer.fov_cy`, fractions of the picture, 0.5 each), the two radii (`layer.fov_r1` 0.75, `layer.fov_r2` 1.5, in half-heights
  of the picture: 1.0 touches the top and bottom edge, a corner is 2.04 away), the ring's and the outer part's rate
  (`layer.fov_ring`, `layer.fov_outer`: Direct3D's codes, 0 = every pixel, 4 = two across, 1 = two down, 5 = 2 x 2,
  10 = 4 x 4; both 5), and the picture's size in the game's pixels (1280 x 720).
- `dk_draw_ndc` (SDK patch 18) answers with bit 1 (2) for a draw of the scene: in a level, up to and with the frame's last
  post draw. The HUD after it, menus and films never get the bit.

## Which draws use it (`DkFoveateDrawWanted`)

A draw the game program marked as the scene's, that writes colour (so no shadow or depth-only pass), into a surface at least
as wide as the eye's picture, and whose viewport is the whole picture (the water's mirror image is a 512 x 512 viewport in the
same surface: left alone). Everything the layer draws by itself (render-target transfers, resolves, clears, the swap) takes
the rate picture off first, in `SetExternalPipeline`; the end of every command list takes it off too.

## What Direct3D says, and what follows from it (read 2027-01-01 in the DirectX specs' "Variable Rate Shading" page and d3d12.h)

- The rate picture: `R8_UINT`, one mip, no render-target flag, `ceil(width / tile)` by `ceil(height / tile)`, its top left on
  the render target's top left, in the state `SHADING_RATE_SOURCE` when a draw uses it. A picture smaller than the target
  means 1 x 1 beyond it: so ours is the size of the eye's picture, not of the whole surface.
- With the default combiners (pass through, pass through) a rate picture is IGNORED. The draw's own rate stays 1 x 1 and the
  second combiner is set to "override", so the picture decides.
- A pixel shader that writes its own depth or stencil value is shaded at full rate whatever the picture says. Here that is
  off (`depth_float24_convert_in_pixel_shader` false, host render targets): the game's own shaders that write depth, if any,
  simply gain nothing.
- A shader that throws pixels away (`discard`, alpha test) throws away whole coarse pixels: cut-out edges (fences, hair) get
  coarser in the ring. Texture detail in the ring drops one mip at 2 x 2.
- 2 x 4, 4 x 2 and 4 x 4 only where the card says "additional shading rates"; asked for on a card without them they become
  2 x 2 (`DkFoveateSafeRate`).

## The log

`foveate: the card can (tier, tile, ...)` once; `foveate on: middle, radii, rates, picture, shading work left` when it goes on
or a dial moves; `foveate off: N draws used a rate picture, set or taken off M times, K pictures made` when it goes off.
"Shading work left" is counted over the tiles (0.44 at the defaults); the card's real saving is measured, not that number.

## Not established by this patch itself

See `modding-notes/2027-01-01b-drk-103-...` for what was measured with it.
