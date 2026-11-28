# DRK-013, the static follow-up: nothing bends a bullet in flight; a hit readout; the code-reading tool fixed (2026-11-28, /pd, static)

**The game was not launched in this sitting and nothing here has been run.** Detail: dossier 6k.

- **`img.py` fixed.** It read code and writable data through the program's section table; the unpacked image is flat.
  Proof: `sub_82181A00` and `sub_82325770` now start `7D 88 02 A6`, 0x82A48A80 reads 0.25, 0x82A2CAD4 reads 2 pi
  `[measured 2026-11-28]`. No note of ours quotes a wrongly read `.data` value in `fn.py`'s `@0x82A...` form (searched).
- **A bullet flies straight.** The flight step (`sub_8231CD90`) is a line trace per tick along the start direction; no
  homing, no aim correction, nothing from the camera `[inferred-static]`. With note 2026-11-28c (the start matrix
  follows the hook to 0.03 degrees `[measured]`) that closes the chain from the hook to the wall, except for the one
  thing only a run shows: the hit itself.
- **That run is now one reading.** `vr_shot_aim.cpp` hooks the hit handler (`sub_8231DF38`, the hit point in r5),
  read only: `shot.hit_off` = degrees between the hit, seen from the muzzle, and the line the shot was started on;
  `shot.hit_dist`; `shot.hits` `[compile-verified 2026-11-28, not run]`. Expected on the simulator: under about 0.5
  degrees at any trim. Several degrees, or a hit count that stays 0, means the read of the hit handler (its
  registers, or the shooter field cluster + 626) is wrong, not that a trim needs turning.
- **The pistols' flag is `weapontargeting`** (item + 580 bit 28), and for the player its side test always passes: the
  player's pistols always shoot along the gun model `[inferred-static + measured bytes]`. So port b044's `shot.aim=2`
  changes nothing for them at trim 0, as measured; it matters for a gun WITHOUT the flag (the camera's direction
  otherwise). Which guns carry the flag is template data, not read.
- The second fire button drives item slot 2 `[inferred-static]`.

NOT established: the hit readout live; which guns lack `weapontargeting`; the pistols' projectile class values
(instant hit or a flying bullet, speed, gravity); the crosshair's source; anything in the headset.

The source in the tree is one step ahead of the installed port b044 (the hit readout); the build tree compiled it,
nothing was installed.
