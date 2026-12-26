# 2026-12-26b: every Darkness power by a test switch (port b106, DRK-068)

Tefa asked to be put in a level with every gun, spare ammo and the Darkness powers, to try the two-handing. Testing only, never shipped.

## What was found (static)

The game's own gated cheats `giveall` and `givedarknesslevel5` (`sub_82126828`, 0x82127908 to 0x821279A4 and 0x82127A90) write these
fields of the player's ClientData (= [character + 396]) `[inferred-static]`:

| Field | Offset | Written |
| --- | --- | --- |
| powers owned (six bits) | +7660 (u8) | OR 63 |
| powers shown | +7659 (u8) | same as owned |
| Darkness level points | +7672 (u16) | 180 = level 5 (table 0 / 15 / 55 / 110 / 180 in `sub_821A8CF0`) |
| energy top | +8553 (u8) | 100 |
| energy | +7656 | 100 |
| powers-off flag | +7164 | cleared when set |
| dirty bits | +7076 (u32) | 256 powers, 16384 energy top, 16 for +7164 |

## What was built

`vr_give.cpp`: `PowersTick` writes only what differs, each tick while a level is live, when `DK_POWERS=1` or the bridge's
`give.powers` is 1. Readouts: `give.powers_writes`, `give.powers_text`. Log line: `[GIVE] the Darkness powers: ...`.
New scripts: `dk_vr_headset_mansion.ps1` (headset; X on the main menu jumps to NY3_Mansion with `ny3+layer1`; `DK_GIVE=all`,
`DK_POWERS=1`) and `dk_ammo.py` (spare magazines for the long guns through the bridge). `dk_vr_headset_hands.ps1` now keeps a
`DK_GIVE` that was set before it.

## What was seen

- Pretend headset, `build-test-b106`, NY3_Mansion: no crash; `owned 00 -> 3F`, three writes then steady; all 14 gun pickups
  answered 1; `dk_ammo.py 2` gave the long guns spares `[measured 2026-12-26, n=1]`.
- Real headset run (`build-home-xr-b106`): the level came up, both ammo rounds were given (29 given, 0 waiting). The readout
  said `powers: 1 | not asked`: the switch was on and had nothing to write. Reading: the fields were already as wanted when
  the level came up, which points at the checkpoint (written by the pretend-headset run) keeping them `[hypothesis]`. Not
  told apart from "the tick did not run".
- NOT seen by anyone: whether the powers can be picked on the wheel and used. Tefa's word is waited for (board row DRK-068).

## Saves

The game saves only by checkpoint; the `Checkpoint` file is rewritten when a level goes live, also after a level jump. Kept in
the save folder's `_named-saves`: `2026-12-26-before-all-guns-and-powers` (the whole folder, taken before any run) and
`mansion-start-all-guns-and-powers.Checkpoint`. Whether a checkpoint keeps the given guns is not proven; the start script
hands everything back on each load.
