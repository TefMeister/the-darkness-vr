# Every gun's own parts move, and a gun shot empty no longer stays dead: ports b093, b094, b095 (2026-12-23, /lm, simulator, Opus)

`[ID DRK-039]` `[ID DRK-027]`. Level NY3_Mansion, `rtv`, session alone. Installed: `build-home-xr-b095` (exe c2bd47d98324,
2 x 3 drawing), saved `DRK-027/v0.1.0-b078`. The Desktop icon "Darkness EVP test" starts `build-test-b095`.

## b093: the parts

Which bone is the slide / handle / pump and which the magazine, and which way the magazine comes out, now stand in each gun's
row of `vr_gun_table.cpp` (`Parts`). Until b092 the 1911's bone numbers were fixed in the code.

| Gun | Result of `dk_moves_all.py` | Seen on a picture |
| --- | --- | --- |
| 1911 | 33 of 33 | (b063) |
| .50 | 33 of 33: rack bone 3, magazine bone 4, 4.40 long | yes: the open port, the magazine out in the hand |
| SO2 | 33 of 33: rack bone 2, magazine bone 3, 3.50 long | yes: the barrel and rod show |
| SMG | 8 of 8: rack bone 2 | yes, with the pull made 7 units long: a small piece stands out behind the gun |
| assault rifle, tactical rifle, riot shotgun | 8 of 8 each: rack bones 3, 3, 1 | no: the hand or the body is in front of it |
| combat shotgun | 8 of 8: bone 3 = the pump, 3.00 | no, the same |

`[verified-live 2026-12-23, simulator, n=1 each]`. "Drawn" means the hook read the bone back at the moved place; for the four
guns without a picture that the bone is the RIGHT piece rests on the pivots `[inferred-static]`. Nothing was seen torn off.
The WW1 rifle (Otherworld only), the revolver and the Mauser were not run. The long guns' magazines have no move row yet.
Number tests: gun_model 26, gun_table 35, part_move 22.

## b094: a gun shot empty stayed dead

The hand reload held back the last round of EVERY gun, so the game never saw 0 and never reloaded; only another weapon freed the
trigger (seen in a log of 2026-12-02, found by the reader). Now only the guns our reload covers hold it back (`HandLoaded`: the
1911, the .50, the SO2). `dk_empty.py` shoots a gun empty and writes down its rounds:

- assault rifle with two spare magazines: 3 of 20 -> 20 of 20, spares 2 -> 1 -> 0, by itself, no button; then the game takes
  the next weapon `[verified-live 2026-12-23, simulator, n=2 refills]`. **This also proves item + 872 = spare magazines.**
- revolver to 0 of 6, SMG to 0 of 30: no spare, the revolver was put away by the game, the SMG stayed in the hand `[n=1 each]`
- 1911 and .50: stop at 1 round held back, as before `[n=1 each]`

## b095: a full .50 taken after an empty 1911 came up dead

Found by the b094 run: 8 of 8 in the gun and the trigger held, because the reload's state was cleared only when the item NUMBER
changed and the pistols all carry number 1. It is now cleared when the ITEM changes. Run: 1911 to empty, then the .50 fires 8
to 1, then the SO2 12 to 1, then the rifle `[verified-live 2026-12-23, simulator, n=1]`. A whole 1911 hand reload after it
(empty, magazine from the hip, pushed home, rack, fires) works `[verified-live, n=1]`.

## Learned on the way

- With `give.select 1` a second rifle REPLACES the first (new uid, spares 0); with `give.select 0` it adds a magazine (+1, +2).
- The game does not keep an empty swap-kind gun in the hand, and an ask by uid for it can go on for ever: `dk_moves_all.py`
  now stops after eight tries (one picture run hung for five minutes on it).
- Switching `fly` off with the pretend head still to one side makes the body walk after it, here off the pier.

## NOT established / left

- An emptied 1911 put away and taken again starts clean: its held-back round can be fired once more. Small; goes with the
  state per item of the reload plan.
- Spares are counted by number: a .50's rounds still fill a 1911 (seen: "1 rounds from the spare" out of an emptied .50 / SO2).
- Nothing of this was worn, and the real app did not drive it.

## From the logs (Gold Digger, read the same session)

- The last run drew 26 frames a second `[measured 2026-12-23, n=1]` with the PC's processor at 100% (many other programs open): say nothing about
  the port's speed from these runs. No new errors: the same six start-up lines in all three runs.
- **A gun's learned place came out far off several times** while the free camera was on or the hands were moving as the gun was
  taken: tactical rifle 6.91 right / -4.67 back, SMG once pointing down (barrel up -0.91), assault rifle 3.78 low, 1911 3.42 left
  `[measured 2026-12-23, n=4 of about 20 learnings]`; in the calm runs it is right. Why is a `[hypothesis]`: it is learned from
  30 draws whatever the hands do meanwhile. If a worn gun ever sits wrong after a quick draw, look here first (`[GUNS] ... n 30`).
