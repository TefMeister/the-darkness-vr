# 2026-12-22 (c): every gun reached, the SMG in both hands, the long guns' other zones live (ports b089, b090, b091)

`[ID DRK-027]` / `[ID DRK-024]`. /pd then /lm, Fable, the pretend headset (OpenXR Simulator + VR Bench), session alone.
Tefa, 2026-12-22, to three questions: "9 a, 10 two hands like the rifles, 11 switch them on" (a = find the way to put
ANY carried gun in the hand; the SMG aims from both hands like the rifles; the long guns' handles, bolts and magazines
take the hand).

## 1. Putting one exact carried item in the hand

- The game's equip-by-number `sub_8217FF98(character, number)` is two steps `[inferred-static 2026-12-22]`: the
  inventory `[[character + 656] + 24]`'s entry `number >> 8`, then `sub_8232A168(inventory, number)` =
  `sub_823299E8` = the FIRST item of that number, then `sub_8217FE10(character, item)`.
- `sub_8217FE10(character, item)` reads the item's own number (+ 320) and uid (+ 628): for an ordinary number it calls
  `sub_823238D0([character + 656], uid, number >> 8, 1, 1, 0, 1)` (select by uid) and only on a 0 answer
  `sub_82323678(.., number, 1, 1, 0, 0)`; a number with bit 0x100 walks the inventories for the item that lists it.
- So calling `sub_8217FE10` with any carried item puts THAT item in the hand. The port: `holster.want_uid <uid>`
  (vr_holsters.cpp `EquipUid`; `holster.uid_equips`, `holster.uid_answer`, -2 = not carried).
  `[verified-live 2026-12-22, simulator, n=6: every ask answered 1 and the drawn model became that gun]`.
- Every pistol-class gun is number 1 (1911, .50, SO2, revolver, Mauser). A second pistol picked up while one is held
  is the game's dual wield: the earlier one moves to inventory 2 as #513 (the SMG: #516) `[measured, n=3]`.

## 2. The four guns' names

Server registry `Content\Registry\Sv.xcr` `[measured 2026-12-22, static: its strings]`: `weapon_gun_50cal`
(also `_black`), `weapon_SO2`, `weapon_ww1_gun_mauser_01`, `weapon_ww1_rifle_01`, `weapon_smg_silenced`,
`weapon_gun_1911_01` / `_02`, the revolvers' `_black` twins. Give table entries 15 to 19 (vr_give_logic.cpp).
Which level's archives hold which model (`Content\Xdf\<level>_Common.XDF`): NY3_Mansion has gun_50cal, gun_so2 and
the three revolvers; OW1_Trench has gun_mauser_01 and ww1_rifle_01. `weapon_OW_Rifle_1` / `_2` (entries 6, 7) draw
the assault rifle in NY3_Mansion; `weapon_ww1_rifle_01` in OW1_Trench draws the WW1 rifle (model 782, item #9).

## 3. What changed in the port

- b089: `holster.want_uid`; the names; the gun table's second and third zones `live` on every gun placed on its model
  (SMG bolt + magazine, combat shotgun loading port, riot shotgun cocking handle + drum, assault rifle cocking handle
  + magazine, tactical rifle charging handle + magazine, WW1 rifle bolt); vr_one_gun.cpp no longer switches a long
  gun's slide and well zones off when the gun is placed on its model (an unplaced long gun: off as before); the SMG
  counts as long by its model (`g_smg_now`), with a fore-end range of 2.8 to 4.0; readouts `guns.part_x/y/z`,
  `guns.well_x/y/z`, `guns.live` (bits: 1 front grip, 2 handle, 4 magazine).
- b090: the give queue (`dkgive::Queue::Next`) hands out the first name that is this character's, whatever waits
  ahead of it for another, and drops a name that waited 5 s for a character that does not come (F-511: on b089 the
  copy of Jackie met at the level's start stopped ticking and every give after the second waited for ever).
- b091: `two.smg_min_sep` 2.5 (the SMG's front grip is 4.07 units from the right hand; the long guns' 6 refused the aim).

## 4. The runs (dk_two_all.py; `[verified-live 2026-12-22, simulator]`, n=1 a gun unless said)

| gun | model | known, barrel along the controller | A B C two hands | D handle: dock, pull, rack | E magazine: dock |
| --- | --- | --- | --- | --- | --- |
| 1911 | 124 | yes | (pistol) | (pistol's own, dk_parts) | (same) |
| .50 | 987 | yes, -1.00 (n=2) | | | |
| SO2 | 3434 | yes, -1.00 | | | |
| revolver | 3441 | yes, -1.00 | | none | none |
| Mauser | 769 | yes, -1.00 (OW1_Trench) | | none | none |
| combat shotgun | 3460 | yes | PASS | none (the pump is the grip) | PASS (loading port) |
| riot shotgun | 2447 | yes | PASS | PASS | PASS (drum) |
| assault rifle | 1021 | yes | PASS | PASS | PASS |
| tactical rifle | 3428 | yes | PASS | PASS | PASS |
| SMG | 1849 | yes | b090 FAIL (hands 4.07 apart, the aim wants 6), b091 PASS n=2 | PASS 3 of 4 | PASS n=3 |
| WW1 rifle | 782 | yes (OW1_Trench) | PASS | docked, rack counted; the pull read 0.52 of 1.6 | none |

- The SMG's one D miss (b091, first start): its line-up was still the first rough one (barrel -0.12 -0.99 0.04, 0.99
  along, so the test did not ask again) and the handle's spot moved while the hand was on it. The test now asks for
  the line-up again below 0.999.
- The revolver's "30 degrees off" of the morning run was a pose taken in the give's own hold; reached by its uid it
  lines up `[disproved 2026-12-22: not a table fault]`.
- A `w1` asked 20 s into OW1_Trench read "no gun seen yet" (model 124 drawn, not identified yet): timing, the same
  minute-one behaviour as F-364.

## 5. Not done

- The long guns' hand reload. The magazine zone holds the hand; B is still the game's own reload for them. In every
  readout a long gun's reserve fields (+ 872 / + 876) read +0 / -1, so its spare rounds are kept somewhere not read yet. **Corrected 2026-12-23: they ARE in + 872, as whole magazines; one given gun
  has none spare. See 2026-12-23b.**
- The handles' own model parts do not move with the hand (vr_gun_model.cpp: the 5-bone pistols only).
- The combat shotgun's pump stroke.
- Nothing of this was worn. The home copy is `build-home-xr-b091`.
