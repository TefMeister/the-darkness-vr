# 2026-12-23 Reader: where a long gun keeps its spare rounds, what the game's reload does, and a plan for the hand reload

From: the background reader of the live session. For: the modding lane, board row DRK-027, "LEFT (a)".
Read only: nothing was started, attached to or changed. Everything about the program is read from the recompiled code,
everything about the guns from the server registry (`Content\Registry\Sv.xcr`), and the log lines from our own old runs.
Speaks to: dossier 6o, `2026-11-29-reload-and-ammo-static.md`, `modding-notes/2026-12-22c-...md` section 5.

## The answer in five lines

1. The spare rounds of a long gun sit in the gun item itself, as whole **magazines**: item + 872. The "+0 of -1" readout
   was true: no spare magazine, and no upper limit (-1 = no cap, not "endless").
2. It was 0 because one given gun is one full magazine. **A second gun of the same kind adds 1.** Our own logs already
   show +1, +2 and up to +32.
3. The game's reload is one small function: rounds = magazine size, spare magazines - 1, all at once.
4. Not every gun works that way. The SMG, the .50 and the SO2 are like the 1911: their spares are other guns of that kind.
5. Seen in a log: a long gun shot empty in our port **stays dead until the weapon is changed**. Fix this first.

## 1. Where the reserve is

| Field of the gun item | Meaning |
| --- | --- |
| + 396 (s16) | rounds in the gun; negative = the "endless" coding, counting up to -1 = empty |
| + 398 (s16) | magazine size; 0xFFFF = never drawn from |
| + 872 (s32) | **spare magazines (a number of magazines, not of rounds)** |
| + 876 (s32) | most spare magazines; -1 = no cap (set when the item is made, `sub_8232B750`) |
| + 584 | flags2; bit 0x1 `unique`, bit 0x2 `throwawayonempty` (the swap kind) |
| + 868 bit 0x40 | "reload asked for" |

All `[inferred-static 2026-12-23]`.

- **At creation** (`sub_8232BC48`, table entry + 48) the template's starting rounds are split: spare = rounds / size, gun =
  rounds % size, capped by + 876; if the gun is then empty and there is a spare, one goes in. `[inferred-static 2026-12-23]`
  The campaign long guns start with exactly one magazine, so: full, 0 spare. `[measured, Sv.xcr]`
- **Picking up a second one** merges it into the first (`sub_8232C488`, + 112): the held gun gets the new gun's spares, plus
  1 if the new gun is exactly full. A partly used one adds nothing. If the held gun is at 0, the rounds go straight in.
  `[inferred-static 2026-12-23]`
- **Seen in our logs** `[measured, logs of build-test-b073, 2026-12-03]`: tactical rifle, one give after another: `25/25 +0`,
  `+1`, `+2` ... `+32`. Combat shotgun at 6 of 12, one more given: `6/12 +0` to `6/12 +1` in 60 ms. The assault rifle
  reads `20/20 +1` in runs of b079, b080, b081 and b088.
- No separate ammo item is involved for the campaign guns. The class for one exists (`CRPG_Object_Ammo`), but Weapon
  overrides the two calls that use it. The key that would name an ammo template (hash 0x20826FD4, item + 784) is in none of the
  weapon templates. `[inferred-static 2026-12-23]` The `object_mp_ammo_*` pickups are the multiplayer's by their name.
- The HUD needs no help: the character's tick copies + 396 and + 872 to the HUD fields every tick (`sub_82193C90`,
  2026-11-29 note). When + 872 is 0 it shows "guns of this number minus 1" instead.

## 2. The game's reload

**The transfer is `sub_8232C140(r3 = item, r4 = the owner's object number)`**, table entry + 204, the same function for
Weapon, Gun, Rifle and ShotGun. `[inferred-static 2026-12-23]` In order: + 400 = 0; asks `sub_8232C058` "may it reload"
(spare > 0 and rounds < size); clears + 868 bit 0x40; rounds = size, + 872 - 1; for a player sends message 4355; plays the
reload sound (+ 880) and item animation 36. **Rounds left in the old magazine are lost.**

The way there `[inferred-static 2026-12-23, re-read]`:
- Button: `sub_8211C540` at 0x8211E510 (bit 0x80): `sub_8232C058` with r5 = 1, a spare > 0, not `throwawayonempty`, then the
  animation impulse (5, 2). With 0 spares the button does not reload.
- By itself: `sub_82193C90` at 0x82194308: rounds = 0 and a spare > 0, not `throwawayonempty`, the same impulse.
- The animation's event sends message 4333 (`sub_8215DE18` or `sub_8219E0B0`); `sub_8214D938` at 0x82153850 calls + 204 and then
  refreshes CD + 9996 (or + 10012 for the second hand). So the rounds arrive at an event inside the animation, not at the press.

**Can it be called alone?** Yes as far as read: it looks at no animation state, only at the item and its owner, on the game
thread, with the owner number = s16 [character + 368]. `[inferred-static 2026-12-23]`; never tried.
**Writing the counts is still the better way**: it is what the pistol's fill does in `GameTick`; the game's function throws
the old magazine's rounds away (against the shared gun rule that they stay yours), plays an item animation over our hand, and
refuses when there is no spare. Keep the call as the fallback if a written count ever turns out not to hold.
CD + 9996 is not refreshed by a direct write (the pistol's fill does not do it either). Its reader is `sub_821ADD60`; what
for was not read.

## 3. Gun by gun

`[measured, Sv.xcr RPGTEMPLATES_EVAL]`; number = item + 320.

| Gun | Number | Rounds / size | Kind | Reload animation set |
| --- | --- | --- | --- | --- |
| assault rifle | 13 | 20 / 20 | magazine | AssaultReload |
| tactical rifle | 14 | 25 / 25 | magazine | AssaultReload |
| WW1 rifle | 9 | 12 / 12 | magazine | AssaultReload |
| Otherworld rifle 2 | 10 | 800 / 800 | magazine | AssaultReload |
| riot shotgun | 20 | 64 / 64 | magazine | ShotGunReload |
| combat shotgun | 21 | 12 / 12 | magazine | ShotGunReload |
| SMG | 4 | 30 / 30 | **swap** | GunReload |
| .50 | 1 | 8 / 8 | **swap** | GunReload |
| SO2 | 1 | 12 / 12 | **swap** | GunReload |
| 1911 | 1 | 7 / 7 | swap | GunReload |
| revolvers | 1 | 6 / 6 | swap | GunReload |
| Mauser | 1 | 12 / 12 | swap | GunReload |

- Magazine kind = flags2 without `throwawayonempty` and without `unique`: guns of one number merge, the reserve is + 872.
- Swap kind = `unique + throwawayonempty`, flags `nomerge`: every gun stays its own item, the reserve is the other guns of that
  number in inventory 0. The logs agree: SMG and pistols show f2 0x..17, the long guns 0x50000. `[measured, logs]`
- **The shotguns are not shell by shell in the count.** They use the same function: all rounds at once. A second event would be
  refused, the gun being full. Any shell-by-shell look is animation only. `[inferred-static 2026-12-23]`
- The Heligun also has number 13. `OW_RIFLE_INFINITE` (11) and the ancient guns (7) have `AMMODRAW 0`: leave them alone.

## 4. Faults in our own port found on the way

1. **A long gun shot empty stays dead.** The shot hook in `vr_hand_reload.cpp` holds back the last round of ANY held gun. Then
   `HoldFire()` blocks the trigger, the game never sees 0 so its own reload does not start, `spares` counts other items only
   (always 0 for a merged gun) so the hip gives nothing, and only `Seat()` or `WeaponChanged()` clear it.
   `[inferred-static 2026-12-23]`
   Seen: the log of build-home-xr-b068, 2026-12-02: assault rifle, 23:12:04 "the last round held back", `1/20 +0`; the state is
   cleared at 23:14:14 by the change to the pistol, nothing in between. `[measured, log, n=1]` B was not pressed in play in that
   stretch, so "B does not free it either" is `[inferred-static]`.
2. **Revolvers and the Mauser:** number 1, so `EjectOwnsB()` takes B, but they have no magazine zone: a magazine can come out and
   never go home. `[inferred-static 2026-12-23]`
3. **All number 1 guns count as one kind.** A .50's or a revolver's rounds can fill the 1911. And `NoteHeld` compares numbers
   only, so a 1911 with its magazine out, changed for a .50, hands that state to the .50. `[inferred-static 2026-12-23]`
4. **The combat shotgun has no rack.** `racked` comes only from the slide zone, which is off on that gun. A rack made due there
   can never be paid: do not ask for one until the pump's stroke is built. `[inferred-static 2026-12-23]`
5. **A magazine dropped with no spare left:** its rounds are still in the count, but the hip refuses, so the gun is stuck with rounds
   in it (the pistol too). `[inferred-static 2026-12-23]`

## 5. Build plan

**Step 0, small, on its own:** hold back the last round only for a gun the hand reload really covers. That alone ends fault 1
(the game's own reload works again on every other gun).

**New `vr_reserve_logic.h/.cpp`** (pure, no SDK):
- `KindOf(flags2, size)`: size <= 0 or 0xFFFF, or `noammodraw` in the template = none. Bit 0x2 set = swap, else magazine.
  Careful: flags2 bit 0x40 (`noammodraw`) also shows for moments on normal guns in our logs (0x50040), so do not decide on one read.
- `PushHome(have, size, mags, bank)` gives new rounds, mags, bank. `bank` = loose rounds from magazines taken out early, ours, per
  gun number. loose = have + bank. If loose >= size: rounds = size, bank = loose - size, no magazine used. Else if mags > 0:
  rounds = size, mags - 1, bank = loose. Else rounds = loose, bank = 0. Always true: rounds + bank + mags x size is unchanged.
- `HipHasOne(...)`: mags > 0, or bank > 0, or the magazine is out and the count still holds its rounds (fault 5).

**`vr_holsters.cpp`, `Readout`:** hand `NoteHeld` the uid, size, flags2 and + 872 too. For the swap kind count only items with the same
number AND the same size (1911 7, .50 8, revolver 6; the SO2 and the Mauser are both 12, told apart by the drawn model only).

**`vr_hand_reload.cpp`:**
- A `NoteGun(kind, well_live, rack_live)` from the hand thread (`vr_one_gun.cpp` already has `g_kind_now` and `g_eff_live`), kept in
  atomics. `EjectOwnsB()` = the well is live and the gun has a kind, instead of "number 1".
- `GameTick`: magazine kind: read + 396 / + 398 / + 872 fresh, `PushHome`, write + 396 and + 872. Swap kind: as now.
- A rack is due only when `rack_live`.
- If the same item's count goes up without us (the game's reload, a pickup), clear empty, rack due and magazine out.
- The state per item uid, not per number (fault 3).
- Never write the count to 0 (the game would start its own reload).

**`vr_gun_table.*`:** one more field per gun, how it loads:
- magazine by hand: assault rifle, tactical rifle, riot shotgun (drum), SMG, .50, SO2, 1911;
- plain fill on B, no magazine step: WW1 rifle, revolvers, Mauser, and the combat shotgun for now;
- later: shells at the combat shotgun's port, one push = one round out of an opened magazine. How that should feel is Tefa's call.

**Seen while writing this:** the live session is adding each gun's own moving parts (port b093, `dkgt::Parts` in `vr_gun_table.*`, not
committed yet). This plan was written against the committed b092 sources. Up to b092 the magazine in the hand and in the gun is drawn for
the 5-bone pistol only. The "how it loads" field fits beside `Parts` in the same row. If b093 also makes the pump count a rack, fault 4 and
its exception fall away.

**Bridge readouts:** `reload.kind`, `reload.rounds`, `reload.size`, `reload.game_mags` (+ 872), `reload.bank`, `reload.covered`,
`reload.resyncs`; and one writable test value, `reload.set_mags`, written to + 872 on the game thread.

**Number tests** (`tests/reserve`, new; a few more in `tests/reload` and `tests/gun_table`): full / partly / empty gun with 0, 1, 3 magazines;
bank below and above one magazine; the held-back round not counted; the unchanged-total rule over many random reloads; size 0 and
0xFFFF; the kinds from the flags2 values in the logs (0x49017, 0x50017, 0x50000, 0x50040); 1911 beside a .50; no rack asked of the
combat shotgun; the count rising by itself; every table gun has a loading way that fits its live zones.

**The live run must show:**
1. Before the change: assault rifle at `+0` shot dry = trigger dead, B does nothing (confirms fault 1).
2. Give the rifle twice: `+1`. After the change, half empty, B, hip, push: `20/20 +0`, bank 10 (at 10 of 20), HUD the same.
3. Shot dry with a spare: hip, push, rack, fires. Shot dry with none: the hip refuses and the game's dry click is heard or not (say which).
4. The game does not start its own reload animation during any of it.
5. The written counts hold after a weapon change and after save and load.
6. SMG: two carried, the second one's rounds go down. .50 and 1911 carried together: neither feeds the other.
7. Riot shotgun once, WW1 rifle and a revolver with B once.

## 6. Not established

- Where in each reload animation the event sits (the animation files were not read), and what item animation 36 looks like.
- Whether a gun dropped by an enemy is always full. If it is partly used, it adds nothing to a gun you already hold.
- What loading a save does with more rounds than the size. **Keep to the size for now**: if the creation split also runs on load, 21 of 20
  would come back as 1 round and 1 magazine. `[hypothesis]` This matters for "one in the chamber" (magazine + 1).
- The bank is ours and is not in the save: loose rounds under one magazine are lost on a load.
- `autoreload` in the templates' flags: the shotguns and pistols have it, the rifles do not; no code reading it was found, and the
  automatic start does not test it where read. `[hypothesis: unused]`
- `RELOADTIME` looks like the time between shots (0.05 SMG ... 1.45 WW1 rifle), not a reload time. `[hypothesis, from the values]`

## 7. Notes to correct

- `modding-notes/2026-12-22c-every-gun-reached-smg-two-hands-zones-live.md`, line 71, and the board row DRK-027 "(a)": "its spare rounds are
  kept somewhere not read yet" / "+0 of -1 in every readout": they are in + 872, and other readouts since 2026-12-03 show +1 and more.
- `engine-research/2026-12-03-reader-give-all-templates.md`, line 39: the shotgun reload set is on the two shotguns, not on
  WEAPON_TACTICAL. `modding-notes/2026-12-03d-...md`, line 87, repeats it.
- `engine-research/2026-11-29-reload-and-ammo-static.md`, 3c and 6: settled, the pistols are the swap kind. Its "preferred" way
  (write 0 and let the game reload) was tried on the pistol on 2026-11-30 and did not work; for a magazine gun with + 872 > 0 it is
  untried.

## 8. The registry can now be read

Three small scripts (`xcrdec.py`, `w.py`, `tab.py`) decode `Sv.xcr` and print any template. They are in the PC's temp folder only: move them
to `dev-archive/tools` if wanted. Check passed: all 15 root pages read and the read ended exactly where the second copy starts (0x171580).
Layout, little-endian copy at file 0x90: page count, 3 numbers per page, root count, 16-bit name hashes (padded to even), then the nodes
{page, w, and c if w is odd}; children = (c & 0xFFFF) >> 1, their block shared by key (page, c >> 16); then each page as size + bytes. A name sits at
page[((w & 0xFFFE) + 1) x 2], its value's header at page[(w >> 16) x 2]. Read from `sub_8276D1D8`, `sub_8276CC98`, `sub_82768358`,
`sub_827684E8`. Key names are matched by the hash in `sub_821F5290` (lower case, h = h x 33 + letter, start 5381, 5381 taken off at the end):
SUMMON_AMMOLOAD = + 396, SUMMON_MAXAMMO = + 398, WEAPON_MAXMAGAZINES = + 876. `[measured: the hashes match]`
