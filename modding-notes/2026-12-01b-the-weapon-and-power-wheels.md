# The weapon and power wheels, and the HUD that eases after the head (port b062, 2026-12-01 morning, Opus)

`[ID DRK-021]` `[ID DRK-020]`. Tefa's order of the morning: *"5 wheels first 6 then mags - games own if you can use them
7 it should smoothy just lag behind all the time, the jump right now isn't good"*; then *"please start it"* (the run
on the pretend headset).

## The HUD panel (DRK-020)

- `vr_hud_anchor.cpp`: `hud.hop` 0 (the new default) = FOLLOW: every frame the panel's heading eases toward the head's
  with time constant `hud.tau` 0.30 s (no still zone, no lock). A steady 45 degree-a-second turn leaves it trailing
  12.8 degrees; a still head is caught within half a degree in 1 s (tests/hud_anchor 17 of 17). The old hop is still
  there behind `hud.hop` > 0. Up / down unchanged (eye level).
- Not worn, not run on the simulator in this form.

## The wheels (DRK-021)

Controls (Tefa's words on the board row): right stick clicked in and held = the right hand's gun wheel; left stick
the left hand's; Y held 0.3 s = the Darkness powers (a quicker Y = the Darkness out / in, now sent on letting go);
point with the RIGHT controller, let go to take the lit (gold) slice; the middle = keep what is in hand. While a
wheel is open nothing fires, and with the right / powers wheel the right stick does not turn or jump. The left thumb
rest picker is gone (`wheel.on` 0 brings it back).

Parts:
- `vr_wheel_logic.cpp` (pure): opening and closing, placing the wheel in front of the head (0.45 m, 0.34 m wide,
  upright, tilt held within -40..25 degrees), the slice a pointing ray crosses. tests/wheel 27 of 27.
- `vr_wheel_draw.cpp`: the picture, 512 x 512, drawn on the CPU (slices, a gold lit slice, a thin ring on what is in
  hand, names by Windows' font drawing). tests/wheel/draw_test 3 of 3 plus pictures. Still, no animation.
- SDK patch 19 (`sdk-patches/19-overlay-in-the-room/`): `rex_xr_overlay` hangs the game's picture in the room as an
  OpenXR quad layer over the eye pictures, uploaded only when it changes.
- `vr_wheels.cpp`: the glue. Guns: the distinct item numbers of inventory 0 (the holsters' readout), the empty hands
  last, picked through the holsters' game-thread hook (`dkhol::WantItem` -> `sub_8217FF98`). Powers: D-pad up / down
  steps the shorter way round, from a COUNTED index (`wheel.power_now`). Left wheel: shown greyed ("LEFT HAND: NOT
  YET") until the left hand holds a gun of its own.
- `vr_xr_head.cpp` now keeps the controllers' pointing poses (`rex_xr_hands_aim`) with every sample.
- `vr_quest_controls.cpp`: tests 29 of 29 (6 new for the wheels).

## Seen on the pretend headset (port b062, NY3_Mansion by the level jump) `[verified-live 2026-12-01, n=1 each]`

- Right stick click held: the wheel appeared in the room 0.45 m ahead (simulator picture: Pistol / Darkness guns /
  Empty hands); pointing at slice 1 lit "Darkness guns" gold, its name in the middle.
- Let go: `[HOLSTER] ... equip weapon number 7 (it answered 1); held before: 0`. Again on slice 0: number 1 (the
  pistol), held before 7.
- A quick Y: `quest pad 0x0100` (LB) sent on letting go; the Darkness came out (picture).
- Y held: the powers wheel opened (4 slices); slice 2 let go: 2 D-pad up steps sent; the heads' glow ended green.
  2026-11-14 saw yellow -> red -> green for two steps, so it fits, but the start colour was not looked at: the game
  taking the steps is `[reported by the log + one picture]`, not proven.
- Tool: `build-scripts/dk_wheel.py` (right / left / powers <slice> <slices> [seconds], tapy, pass).

## Not done

- The game's own number for the selected power (a gsnap / gdiff across one D-pad step), the powers' real order and
  names, and which are unlocked (greyed slices): the next live run.
- Gun names other than the three known (#0, #1, #7): from the item's template name, a live read.
- The D-pad pulse is 6 pad reads (~25 ms here); if the game misses steps in the headset, lengthen it.
- Not worn.

## Builds

Port b062: `build-test-b062`, installed as `build-home-xr-b062` (the Desktop icon), SDK DLL with patch 19; saved
`wheels/v0.1.0-b056`. Includes b061 (endless spare ammo for testing) and everything before it.
