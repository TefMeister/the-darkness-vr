# DRK-105: worn b158, the dark frame is rejected; b159 shows no effect at all (2027-01-01, late evening)

## What Tefa saw (b158 on the real headset)

- "the vignette and spiky tentacles have to be removed, as they follow head movement and it just doesn't look good in VR,
  so no effect at all." `[reported]` The frame was SDK patch 29's second picture, fixed to the head. A picture fixed to
  the head is the thing that does not work here; the drawing itself was not the complaint.
- "framerate is so much better now! bet there are still spots where it drops below 72 fps." `[reported]`
- The counters of that run, read from the game before it was closed: three speeches, 2,876 screen passes a second in the
  three seconds before a speech and 3,035 during it (no drop), 141 frame uploads, none refused. `[measured, n=1 run]`
- That run has no temperature log: the Desktop icon's start keeps none. F-758 stays open.

## What was changed

- `dev-archive/port-project/src/vr_voice_fx.cpp`: `veil.on` starts at 0 (never) instead of -1. `fx.voice_off` stays 1, so
  the game's own screen effect is still not drawn. Nothing is drawn in its place.
- The frame's code (`vr_veil_logic.h`, its 28 checks) and SDK patch 29 stay in, unused; `veil.on 1` still shows the frame
  for a look. `[compile-verified]`
- Port b159 (`build-home-xr-b159`, exe f405b6d1f92e), cloned from b158. Started once through the icon's start file:
  `veil.on` read 0, `fx.voice_off` 1, no uploads; the cooler cap was on while it ran and off after the game's own quit.
  Only the main menu was reached in that start, so no speech was heard on b159. `[verified-live 2027-01-01, n=1]` for the
  default only.

## Lesson

A head-fixed picture is the wrong tool for anything Tefa looks at for more than a moment (the rule "room screen, never
head-stuck" already said so). The Darkness' subtitles (DRK-106) go on the room screen where the HUD floats.

## New rows from the same wear

DRK-106 subtitles at the HUD's place, DRK-107 a Darkness power meter in the snake heads' colours, DRK-108 the B HUD shows
only the ammo count, DRK-109 the ammo counter always on, DRK-110 the ammo count only on the magazine in the hand; faults
DRK-111 (B on the revolver swaps to the pistol), DRK-112 (B with an empty gun shows no HUD), DRK-113 (only the front of a
snake bends when pushed), DRK-114 (the snakes' eye glow stays behind when a head is pushed).
