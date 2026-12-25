# Ten holster slots, any gun in any of them, and the gun wheel on B (DRK-063, DRK-064, DRK-046): port b101, built, NOT RUN

2026-12-25, /pd, Opus, no game running. Installed stays b098. b101 = `build-test-b101`: a clone of `build-test-b099` with one new file, the
program (282c3d6349d6). The graphics file is b099's, not b100's (nothing of the program includes the header SDK patch 22 changed: read from the
build's own dependency list).

## What Tefa asked for (2026-12-25)

> "have short and long press on all 5 holster spots - 2 hips 2 shoulders and 1 right back so basically have 10 holster spots in total for RG
> alone, then have only left back slot for a dual gun option ... i need a way to be able to put guns in whatever holsters i want to, or have the
> ones i don't need in the inventory just sitting there until i have ammo for them. that includes darkness guns"

How a gun is chosen for a holster: *"aim with the controller and let go of B to pick it"*. The journal stays on the menu button only, both back
spots are for guns: *"9 ok"*.

## What b101 does `[compile-verified 2026-12-25]`, the rules `[verified-numerically 2026-12-25]` (tests/slots 41 checks, wheel 38, buttons 37)

- **B held 0.25 s opens the gun wheel**, aim, let go = that gun comes into the hand (`wheel.b_hold`; 0 = never). The right stick clicked in still
  opens it too. A quick B keeps its job.
- **What that changes for the pistols:** B drops the magazine when B is LET GO, not when it is pressed (a held B is the wheel's). The left hand's
  catch is decided at that moment too.
- **A gun picked on the wheel waits for a holster**: the next right grip at a spot puts it there and it leaves the hand. It stops waiting at the
  first shot, or after 10 s (`holster.place_ms`). Whatever lived in that slot has none now; a gun lives in one slot only.
- **Five spots, short and long** (`vr_holster_logic.h`, `vr_slots_logic.*`): the right back is Silent Hill 2's place (22 cm right, 35 down, 30
  behind). The press is Silent Hill 2's too: let go = short, kept held 0.4 s = long (`holster.long_ms`); a spot with one gun to give gives it at the
  press; at the held gun's own spot it goes back at the press.
- **A slot remembers the kind of gun**, not the one item: thrown away, the slot is silent until another is found. Pistols are told apart by magazine
  size (b099), every other gun by its number.
- **Until a gun is put anywhere** the right hip gives a pistol as in b099 (the kind in hand last), but never one that has a slot of its own. The other
  nine slots are empty.
- Kept in `reframework/data/holster_slots.txt` beside the program, plain text; `dk_clone.py` carries it to the next build. `holster.reset 1` = as at
  the first start.

Not there: a buzz at the long press (the port cannot buzz a controller yet), and any sign in the headset of which gun lives where. The left back
spot is kept free for the second gun (DRK-065).

## My own choices, for Tefa to judge

0.4 s and not 0.25 s for the long grip (as Silent Hill 2); the 10 seconds; the right stick kept as a second way in. The one risk in play: a gun
picked on the wheel, no shot fired, and within 10 s the right hip squeezed for the pistol: the picked gun is then PUT there.

## The run that decides it (pretend headset, NY3_Mansion)

`dk_place.py ... --keep` on `build-test-b101`, then `python dk_slots.py` (about two minutes, one shot fired); `dk_slots.py leave`, restart the game,
`dk_slots.py kept`; then `dk_dc.py` whole (its `pistols` part is b099's run, `b` the eject) and `dk_reload.py`. A picture of the open wheel: the names
must fit their slices. b099 must FAIL `dk_slots.py` (B opens no wheel there). All pass: install as `build-home-xr-b101`, `faults.py fixed F-546`; b099
then needs no run of its own.
