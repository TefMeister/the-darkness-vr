# Every pistol carried can be taken out (DC-004, F-546, DRK-054): port b099, built, NOT RUN

2026-12-25, /pd, Opus, no game running. Installed stays b098; b099 waits as `build-test-b099` for its run.

## The fault

Every pistol has the item number 1 (1911, .50, SO2, revolvers, Mauser) `[measured, Sv.xcr]`. The weapon wheel listed each number once and
asked for a gun by number, the right hip the same, and the game answers with the first item of that number `[inferred-static 2026-12-22]`. So with
the 1911 and the .50 carried the wheel showed one "Pistol" and the .50 stayed in the bag.

## What b099 does

- **A kind of gun = the item's number (+ 320) and its magazine size (+ 398) together:** 1911 7, .50 8, SO2 12, revolvers 6
  `[measured, Sv.xcr; the kept logs show number 1 with sizes 6, 7, 8 and 12]`. New pure file `vr_carried_logic.*`, desk test `tests/carried` (20 checks).
- **The wheel** shows one slice a kind, with names (1911, .50 pistol, SO2, revolver, SMG, the rifles and shotguns: until now most read "Weapon 13").
  Letting go on one equips that exact item (`sub_8217FE10`, the road of `holster.want_uid`, `[verified-live 2026-12-22, n=6]`).
- **The right hip** gives the pistol that was in hand last (my choice, for Tefa to judge). Nothing remembered, or one kind of pistol only: the game's own call as before.
- **A spare is another gun of the same kind.** Before, the 1911's reload could take its rounds out of the .50 (the reader's fault 3 of 2026-12-23).
  What that changes in play: with a 1911 and a .50 and no second 1911, the 1911 has no spare magazine at the hip.
- A kind that was thrown away while the wheel stood open is refused ("not carried"), never swapped for another pistol.

Known limits: the SO2 and the Mauser are both 12, so the Mauser reads "SO2" (it is only met in the Otherworld, the SO2 only in the city).
Two 1911s stay one slice on purpose: the second is the first one's spare.

## The run that decides it (pretend headset, NY3_Mansion)

`dk_place.py ... --keep`, then `python dk_dc.py pistols`: gives the .50 and the SO2, takes each pistol from the wheel, counts its spares, puts the last one
away at the hip and takes it out again. The same on b098 must FAIL (the wheel has one pistol there): run it once, or the test proves nothing.
Also once: `dk_dc.py` whole (b, two, still), `dk_reload.py`, and a picture of the open wheel (the names must fit their slices).
All pass: `build-home-xr-b099`, save the build, `faults.py fixed F-546`.
