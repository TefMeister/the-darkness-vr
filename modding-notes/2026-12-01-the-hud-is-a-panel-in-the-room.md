# The HUD is a panel in the room (port b060, 2026-11-30 late to 2026-12-01 00:20, Opus, simulator)

`[ID DRK-020]`. Tefa: *"can you please get hud to center and then not follow head without any lag, rather stay put up
and down and only move left and right when the headset moves more than 30 degrees each way - then smoothly but quickly
hop to the position of the headset and when it locks to the new position, then move again only when head is moved
past 30 degrees left or right"*. Fable not available: *"please use opus"*. Runs on the simulator with Tefa's yes; the
last ones while Tefa was away (*"take your time for as long as you need, i'm off pc for 30 minutes'ish"*). The search
that led here: note `2026-11-30c-where-the-hud-is-not.md`.

## How the HUD was found

- It never reaches the vertex constants as a flat projection and is not drawn in screen space (VTE 0x43F like the
  world). So SDK patch 18 (`sdk-patches/18-hud-draws-ask-the-game.patch`) asks the game, for every draw, whether to
  change its NDC scale and offset (`dk_draw_ndc`, `vr_hud_draws.cpp`).
- Tefa's screenshots showed what the HUD is: the caption, a pistol icon with rounds in each bottom corner,
  "Objective Updated" at the top. They come and go by themselves.
- A frame-end record (the kinds among the last 16 real draws before each swap) gave two groups: the post-processing
  chain in every frame, ending with ONE draw of vs 4FA9486610B42A92 / ps C57519CE18756580 (exactly once per frame,
  the last draw of every frame without a HUD), and a group that is last only sometimes. Halving that group drew the
  caption at half size toward the middle with the world untouched `[verified-live 2026-11-30, simulator, n=1]`.
- Rule used: **every draw after that post-processing draw, up to the swap, is the HUD** (except the SDK's own
  screen-space copies). It catches all 2D elements, whatever their shaders.

## The panel

- Shrunk to a centred 16:9 panel, `hud.w` = 0.55 half-width as a tangent (about 58 degrees wide), at eye level
  (`hud.pitch` 0).
- Its heading is kept in the room (`vr_hud_anchor.cpp`, tests/hud_anchor 11 of 11): still while the head is within 30
  degrees (`hud.hop`) left or right; past that it eases to the head (time constant `hud.tau` 0.07 s: about 0.3 s) and
  locks there.
- Shifted per frame by the angle between the panel and **the head sample that frame was drawn with**: the swap's slot
  (vr_viewport_probe.cpp, `dkvp::PairOfSwap`) gives the pair, the pair's sample is the one the headset shows the frame
  with (vr_xr_head.cpp hands each new pair to `dkhudd::NotePairHead`). So no lag: the panel moves with the world.
  Every HUD draw in the runs took its own frame's sample (`hud.by_slot`), never the fallback (`hud.by_latest` 0).

## Seen on the simulator `[verified-live 2026-12-01, n=1 each]`

- The save icon, "Objective Updated" and the captions drawn small in the middle.
- Head 20 degrees left: the world slid 105 px (20.6 degrees, measured by correlating the horizon band) and the HUD
  100 px (19.7 degrees): the HUD holds still in the room.
- Head straight to 45 degrees: `[HUD] the panel hops (head -45.0, panel -10.8)` then `locked (head -45.0, panel -45.0)`
  0.31 s later; "Objective Updated" back in the middle.
- Head 20 degrees down: the horizon rose 80 px and "Objective Updated" 85 px: the panel stays at eye level.

## Not established

- Not worn. The panel's size and height are first picks (bridge `hud.w`, `hud.pitch`); the ammo icons were never
  caught on screen by our grabs (they fade), only in Tefa's screenshots.
- The panel is at infinity (no depth between the eyes).
- If the game's post-processing chain changes (another level, a setting), the marker draw may differ: then the HUD is
  left where it was (no harm), `hudd.probe` + `hudd.dump` find the new one.

## Build

Port b060: `build-test-b060`; installed as `build-home-xr-b060` (the Desktop icon), with the SDK's rexgpu-xenos.dll
rebuilt with patch 18; saved `hud panel/v0.1.0-b054`. Includes b055 (holsters, slide, well, hand reload).
Tools: `dk_hud_burst.py`, `dk_hud_bisect.py` (its picture test did not work on the bright beach; kept for darker
places), `vr_hud_probe.cpp` (the c0-c3 probe that ruled the constants out).
