# Holsters, the slide and the magazine well (port b052, 2026-11-30 evening, Opus, simulator)

`[ID DRK-015]` `[ID DRK-004]`. Tefa, 2026-11-30: *"can you work on adding grip points to handguns in the darkness? the
slide, manual mag insert, holster spots, slide racking and RG to take out a weapon from the 4 holster spots? that in
the order that makes sense to do them in"*; then *"pc all yours"*.

## The order chosen

1. **Holster spots + the right grip draws** (first: it is how a gun gets into the hand, and it needs nothing from the
   reload work).
2. **The grip points on the pistol: the slide and the magazine well** (the hand side of both reload steps).
3. **The magazine by hand** (what a magazine pushed home DOES to the gun; needs a decision, below).
4. **Racking** (what a rack does: only meaningful once 3 exists; the hand part is done in 2).

1 and 2 are built and run on the simulator; 3 and 4 have their hand part done and their gun part waiting.

## 1. Holsters (`vr_holster_logic.cpp`, `vr_holsters.cpp`, tests/holsters 12 of 12)

- Four spots, the shared Visceral layout with Silent Hill 2's headset-tuned numbers (from the headset, turning with
  the head's left / right only): right hip, right shoulder, left shoulder, left hip; in at 18 cm, out at 26 cm.
- The right grip squeezed inside a spot (rising edge only: a grip already held when the hand passes a spot does
  nothing) asks for that spot's weapon. At the held weapon's own spot it puts it away (the empty hands).
- **The game's own equip:** `sub_8217FF98(character, item number)` `[inferred-static 2026-11-30]` (the character
  message handler calls it with msg + 4 at 0x82151680; it finds the item by number, number >> 8 = the inventory, and
  equips it through `sub_8217FE10` -> `sub_823238D0` / `sub_82323678`, CRPG_Object_Char's select). Called right after
  the character's own button handling (`sub_8211C540`), for the character whose ClientData is the player's kind.
- **Inventory 0 in NY3_Mansion** `[measured 2026-11-30, simulator, n=2 runs]`: `#1` twice (the pistols, class 3,
  flags2 0x49017), `#0` (the empty hands, class 0), `#7` twice (the Darkness guns). The inventory walk: character
  + 656 = the RPG object; + 24 its inventory list (+ 4 count, + 24 array); an inventory's + 24 its item list; the
  selected item's + 628 is at inventory + 56 (mode + 60 == -1) or + 68.
- **DRK-015's open question settled:** the pistols' flags2 0x49017 has `throwawayonempty` (0x02) and
  `nolastthrowaway` (0x04), class 3: **the pistols are the SWAP kind** (an empty pistol is thrown away and a spare
  drawn; no magazines in the game's data) `[measured 2026-11-30]`.
- Run `[verified-live 2026-11-30, simulator, NY3_Mansion]`: empty hands, right grip at the right hip -> one pistol in
  the right hand (picture); again -> put away; again -> out again (port b052); left hip and right shoulder -> "an
  empty spot"; `holster.want=7` -> the Darkness gun replaced the pistol (picture).
- **Only the right hip has a weapon yet** (the pistols, number 1). The other three spots' numbers are not known: the
  campaign guns are not in this inventory. portingpete's port lists the campaign firearms by template name
  (`weapon_smg`, `weapon_shgcombat`, `weapon_automatic`, ... PR #179); granting them late needs their resource
  loading, a job of its own. Planned table (SH2's): right hip handguns, right shoulder shotguns, left shoulder rifles,
  left hip the SMGs. Bridge: `holster.id0..3`, `holster.inv` (the readout), `holster.want` (test).

## 2. The slide and the magazine well (`vr_gun_parts.cpp`, tests/gun_parts 17 of 17)

- Replaces the one-zone dock (`vr_gun_dock.cpp`, kept for its test): the front grip behaves exactly as before, checked
  against the old code step for step over 2000 random samples.
- Two new zones with the Grip Zones window's own keys: **"part"** (START: SLIDE / PUMP / BOLT) and **"well"** (LAND:
  THE WELL). The left grip docks the hand OPEN on the nearest zone in reach; the left trigger closes it (Tefa's rule of
  2026-11-09). On the slide the closed hand pulls it back up to its travel (4 cm) and the hand rides back with it
  (2026-11-23 rule); past 80 % and let go, or pushed home closed, = one rack. In the well the closed hand pushed up the
  handle 2.5 cm = one magazine in.
- The Grip Zones link now reads and writes all three zones (`only: grip, part, well`).
- Run `[verified-live 2026-11-30, simulator, n=1 each]` (`dk_parts.py`): docked on the slide 0.0 units from its spot,
  closed, a 5 cm pull + let go = rack 1; a 2 cm pull = no rack; docked in the well, closed, a 3 cm push = magazine 1.
- The spots are first guesses (slide: above the right hand at the slide's back end; well: under the handle). From the
  pretend head the left sleeve covers the gun, so where the hand really lands is for the headset.

## Not done, and why

- **The hand poses:** open / closed on the slide and in the well need Hand Poser poses (the link exists since port
  b033); nothing poses the fingers yet.
- **A rack and a magazine do nothing to the gun yet.** For the swap-kind pistols the planned least-risk route stays
  the reader's (engine-research 2026-11-29): keep the last round (hook `sub_82325CA8`), our own "empty", and on the
  hand reload write item + 396 = 0 once so the game's own swap runs.
- **The magazine itself:** the game has no magazine model for the pistols (they are swapped whole). Where the left
  hand takes a magazine from (the left hip is the RG's SMG spot in the shared table; SH2 has the ammo pouch there for
  the LEFT grip) and what is seen in the hand is Tefa's call.
- Holster Zones (the window) still knows only Village; a link like Grip Zones' is a later step.
- No buzz when the hand enters a spot: the SDK has no haptic action (already a board row).

## Build

Port b052 (`build-test-b052`; b051 = the first holster version), installed as `build-home-xr-b052` (the Desktop
icon starts it), saved `one gun/v0.1.0-b051`. Not worn. New tools: `build-scripts/dk_holster.py`, `dk_parts.py`.

## Later the same evening: the hand reload (port b054)

Tefa's answers: **8 yes** (the magazine comes from the LEFT HIP with the left grip; an empty closed hand is fine until
there is a model), **9 yes** (the spots as in SH2: right hip handguns, right shoulder shotguns, left shoulder rifles,
left hip SMGs; the numbers of the last three still to be read).

Built (`vr_reload_logic.cpp`, tests/reload 14 of 14; `vr_hand_reload.cpp`):
- **The last round held back:** a hook on the shot's count `sub_82325CA8`: for the right hand's item, the shot that
  would leave 0 runs with 0 rounds used; the gun is "empty" (ours) and the trigger is held back. The HUD shows 1.
- **A magazine from the left hip:** the left grip's rising edge with the left hand at the left-hip spot gives one, only
  while a spare pistol with rounds is carried. With it in hand only the well catches the hand (the front grip's spot sits
  2.5 units from the well's and would take it otherwise); without one the well is off.
- **Pushed home:** the magazine's rounds come out of the fullest spare pistol of the same number: the held gun topped
  up to its magazine size (from 0 when it was empty), the spare losing as many.
- **A rack is due after an empty reload** (the 2026-10-31 rules); the trigger is held until the slide is racked.

First tried: the held item's rounds written to 0 for the game's OWN swap. **The game did not swap**: not by itself,
not on a trigger pull, not on its reload button `[measured 2026-11-30, port b053, simulator, n=1 each]`. Its swap
has conditions not read yet (dossier 6o: `sub_82193C90` 0x82194EF0.., `sub_8218C4E0`); the spare transfer replaced it.

Run `[verified-live 2026-11-30 22:14, port b054, simulator, NY3_Mansion, n=1]` (`dk_shoot.py`, `dk_reload.py`,
`dk_parts.py`): 9 pulls fired 7 (7 -> 1 shown, the 7th held back, 2 pulls blocked); the left hip gave a magazine (1
spare); pushed home: "7 rounds from the spare, the gun now 7 of 7"; a pull before the rack: nothing; rack; 2 pulls:
7 -> 5. Then 6 more emptied it again and the hip gave nothing ("no spare carried"). The emptied spare stays in the
inventory at 0 rounds (the game did not clear it away in this run); it no longer counts as a spare.

Port b054: `build-test-b054`, installed as `build-home-xr-b054` (the Desktop icon), saved `one gun/v0.1.0-b052`.
Not worn. New tool: `build-scripts/dk_reload.py`.

Still open: Hand Poser poses (closed hand with a "magazine", open / closed on slide and well); the HUD shows 1 while
empty; the game's own reload button (B) still does what it did (nothing for these pistols); the other three spots'
weapon numbers; a dropped magazine is simply gone.

## Later still: the gun's "up" was the wrong row (port b055)

Tefa, after wearing port b050 (the state file in its folder last written 2026-11-30 01:08): *"last time it still sat
too high up and too much to the left, about 6cm too high and 3 cm too much to left"* `[reported 2026-11-30, n=1 wear]`.

Cause, from our own measurement of 2026-11-28 (note 2026-11-28c): the controller row the code called F ("pointing") is
minus the grip pose's Z, which runs along the controller's HANDLE (little finger to thumb), and the pistol's barrel
sits 89.76 degrees from it. So on the pistol **F = up, Y = along the barrel (+ = back), X = right**. b050's "5 cm
lower" was along Y: it moved the hand 5 cm along the barrel and left the height alone; b052-b054's slide and well spots,
the slide pull and the well push were laid on the same wrong rows, and so were the Grip Zones window's up / forward
sliders `[hypothesis]` (from the 2026-11-28 measurement; not seen in the headset).

Port b055: the front grip 6 cm down (along F) and 3 cm right (along X) from b050's spot; the slide above the hand along
F and pulled back along +Y; the well under the handle along F and pushed up along +F; the window's sliders on the right
rows. Tests 17 of 17. **Not run in the game**: the Grip Zones file in the new folder was cleared (it held only b050's
own starting numbers) so the new built-in spots are written at the first start. Installed as `build-home-xr-b055`
(the Desktop icon), saved `one gun/v0.1.0-b053`.
