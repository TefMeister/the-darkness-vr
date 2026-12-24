# The water's mirror picture did not know how wide our view is (F-586, DRK-057, port b098)

Tefa, 2026-12-24, on the mansion's beach (an old build on the monitor): "water in this level shifts strangely when camera moves left and
right". The same was in b097, and in every build since b018 (10 November), when the view became as wide as the headset's.

## What was wrong

The game draws a reflection in two steps:

1. The world upside down into a 512 x 512 picture, through a COPY of our view. That copy is set by its scale (viewport `+256` = 1, `+268` =
   0.8 x our own `+268`), not by an angle: a quarter wider than the screen, so the ripples have something to read at the edges.
2. The water model (`sub_824C2348`) works out on the processor where each point of the water lies in that picture, from `+268` times the same
   0.8, and hands it to the water's shader (pixel shader `0FD0A9978AF4A423`, texture 0) as a vertex value.

Our wide view is a wide angle plus a sideways trim, `+224` = 1.7778. The copy takes the trim along; the water's lookup does not know it. So the
mirror picture is 1.78 times too large sideways: a rock's reflection lies 1.78 times as far from the middle as the rock, and slides when the
view turns. Up and down was always right.

| the mirror's own projection | sideways | up and down | the lookup wants |
| --- | --- | --- | --- |
| b097 | 0.6478 | 0.3644 | 0.3644 x 0.3644 |
| b098 | 0.3644 | 0.3644 | 0.3644 x 0.3644 |

`[measured 2026-12-24, simulator, DK_PS_LOG]`; the lookup's side is read from the code `[inferred-static]` and proved by the pictures.

## The cure

`vr_wide_view.cpp`, `MirrorKeepsItsOwnWidth`: a view set by its scale, that carries our trim and has another shape than the screen, gets the
game's own 1.0 back before it is built. `view.mirror_fix` (or `DK_MIRROR_FIX`) 0 = as before. Two such views were seen: this 512 x 512 one and
an 800 x 800 one in the start films, which never carries the trim. `[verified-live 2026-12-24, simulator, n=1]`: with the head at seven angles
the wall, the rock and the lighthouse mirror straight below themselves; with the switch off in the same run they do not. 64.4 pairs a second
with, 65.1 without: free.

## Tried first, and wrong

- The trim in the pixel shape (`+276`) instead of the zoom (`+224`): the picture stayed exactly as wrong, because the copy carries `+276`
  along as well. `[disproved 2026-12-24]`. The switch was taken out again.
- `dk_water.py`'s band numbers cannot judge this: the sand under the water moves with the view and outweighs the reflection. Look at its
  pictures: a thing and its mirror must stand one below the other at every angle.

## Useful again

`DK_PS_LOG=<file>` (SDK patch 20, made longer today) writes each shader once per drawn size, now with the vertex shader and its constants: `v0`
and `v1` are the projection, so it shows which view ANY picture in the game is drawn with. The next "this one effect does not fit the wide
view" starts there.
