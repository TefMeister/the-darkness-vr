# 2026-12-26c: every gun reloads by hand (port b108, DRK-069); the powers wheel on the left controller (DRK-072)

Tefa 2026-12-26: "please focus on getting manual reloading on every gun. so each of the guns in the game can be manually
reloaded, has a mag in the pouch and the racking works." Built by the plan of
`engine-research/2026-12-23-reader-long-gun-reserve-and-reload.md`, section 5. Session alone, pretend headset.
Installed: `build-home-xr-b108` (exe ab9c219efc7b), saved `DRK-069/v0.1.0-b083`; the Desktop icon starts it. b107 was the
same without the wheel change and was only ever a test folder.

## How each gun loads now

| Gun | From the left hip (LG) | Into the gun | Rack after running dry | B |
| --- | --- | --- | --- | --- |
| 1911, .50, SO2 | magazine | pushed home in the well | slide (LG + LT, pull) | ejects |
| SMG | magazine | pushed home in the well | bolt | ejects |
| assault rifle, tactical rifle | magazine | pushed home in the well | cocking / charging handle | ejects |
| riot shotgun | drum | pushed home under the receiver | cocking handle | ejects |
| combat shotgun | shells | in on reaching the loading port | a stroke of the pump (LG on the pump, LT, pull back, forward) | the game's own reload |
| WW1 rifle | clip | in on reaching the top of the receiver | bolt | the game's own reload |
| Mauser | clip | in on reaching the top, ahead of the bolt | bolt (the pistols' slide spot) | the game's own swap |
| revolver | rounds | in on reaching the cylinder | none | the game's own swap |

- The last round of every one of them is held back (the game never sees 0, so it never reloads or swaps by itself); the
  trigger is dead while empty and while a rack is due.
- The reserve: the pistols, revolver, Mauser and SMG fill from another gun of their kind carried (the swap kind, flags2 bit
  0x2); the rifles and shotguns from spare magazines at item + 872, written by us together with + 396. Rounds in a magazine
  taken out early go to our own bank per gun number (`reload.bank`); bank + gun reaching a whole magazine costs no spare.
- One push fills the whole gun, also the combat shotgun's 12 shells: the game has one count and one fill. Shell by shell is
  a later choice of Tefa's.
- The reload state is kept per gun (item address + its uid, 16 guns): an emptied gun put away and taken again is still empty.
  It is thrown away when the game raises the count behind us (B on a rounds gun, a pickup): `reload.resyncs`.
- A magazine dropped with no reserve left: the hip hands its rounds back (they never left the count).
- New zones, first guesses, to be tuned in Grip Zones: the revolver's cylinder {0, -1.7, 2.3}, the Mauser's clip
  {0, -1.0, 3.2} (around the right hand: right, back, up), the WW1 rifle's clip {3.5, 0, 2.8} (on its model).
- No magazine is drawn in the left hand for the long guns (the hand is closed and empty); the pistols' is drawn as before.
  The magazine in the gun is folded away while it is out on every gun that has one as a bone.

Files: `vr_reserve_logic.h`, `vr_pump_logic.h` (new, pure), `vr_hand_reload.cpp` (rewritten below its head comment),
`vr_gun_table.*` (Load, ammo, RackLive, PumpRacks), `vr_reload_logic.*`, `vr_one_gun.cpp` (seat on reach, the pump, a
hand_space gun's own zone spot), `vr_wheels.cpp` (DRK-072). Tests: `tests/reserve` 20, `tests/pump` 13, `tests/gun_table` 38;
all 26 folders pass.

## What was run (`dk_reload_all.py`, new)

Per gun: covered, shot dry, trigger dead, hip, loaded, rack due and trigger dead, racked, fires; magazine guns also B with
rounds in, a fresh magazine, fires. `[verified-live 2026-12-26, simulator, n=1 each]`:

- NY3_Mansion: assault rifle, tactical rifle, riot shotgun, SMG, combat shotgun (pump rack), revolver, .50, SO2: every line
  PASS (the assault rifle's two "FAIL" were the test wanting exactly one shot from an automatic gun; fixed in the test).
- OW1_Cannon: WW1 rifle, Mauser: every line PASS.
- The 1911: its line in the list ran on a mixed-up hand (the game had swapped the SO2 in under number 1); one reload of it
  was seen in that run ("6 rounds from the spare gun, the gun now 6 of 7", rack, fires). Not run cleanly on b108.
- No crash or exception line in any of the logs.

NOT seen: anything in the real headset; whether the new zones sit where the hand expects them; the look of the pump and the
bolts moving (numbers only); a save and load with written spare magazines; DRK-072 (built, not run at all: the pretend
headset test for the wheel was not done).

## Learned on the way

- **OW1_Trench kills a still player, again** (KNOWN.md already said so; this run ignored it and read nonsense from a dead
  Jackie: a dead player holds no drawn gun, so the gun reads "not covered"). Tefa: "why don't you just use another level?"
  **OW1_Cannon is quiet**: both Otherworld guns draw there and nothing shot at the player for four minutes.
- The game's `godmode` through `DK_DEVMENU_GAME_CMD` did not go in from the pretend headset: `dk_god.py` pressed menu and
  the doorway button and only matched the main menu's old log line. Not working; kept as a start.
- A second swap-kind gun given with `give.select 0` can change what is in the hand: the test takes the wanted gun again.
- `reload.set_mags` is written to whatever gun is held at that tick: a 1911 once got "+1" spare magazines from it (shown
  on the HUD only).

## Inspector

`vr_one_gun.cpp` is 846 lines (soft limit 800): fix later, DRK-069's row (move the zones' set-up block into its own file).
