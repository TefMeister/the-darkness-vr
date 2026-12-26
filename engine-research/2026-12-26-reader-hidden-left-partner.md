# A pistol kind vanishes from the wheel while it is the game's hidden left partner: the smallest fix

From: the background reader of the live session of 2026-12-26 (second question). Static only: the generated code and
the port's source (`src/DarknessRecomp/src` of the build tree). **Nothing launched, nothing attached, nothing run.**
Goes with `2026-12-26-mod-two-different-guns-reader.md` (same folder; its "pairing steps" are quoted by number here)
and with DRK-015 / DRK-054 / DRK-065. Every claim `[inferred-static 2026-12-26]` unless tagged.

The live fact this answers `[measured 2026-12-26, b101, n=1, the main session]`: .50 in the right hand (inventory 0,
uid 8), inventory 2 holds `*#513 uid 25 class 3 f2 0x80050017 [12/12]` = the SO2, taken as the left partner and
hidden by `gun.one`; inventory 0 had grown to three 1911s and three .50s.

## 1. Where the port lists what is carried

All of it is one readout, `Readout()` in `vr_holsters.cpp` lines 158 to 225:

- line 77: `kReadoutInvs = {0, 2}`: both inventories are WALKED, but
- lines 184 to 191: only `r == 0` (inventory 0) items go into `seen[]` / `items[]`; inventory 2 only reaches the text
  of `holster.inv`;
- lines 208 to 215: the spares of the held kind are counted over `seen[]` (so inventory 0 only), handed to the reload
  at line 216 (`dkreload::NoteHeld`, used in `vr_hand_reload.cpp` lines 141 to 147, 187 to 196, 212);
- lines 220 to 222: `g_last_kinds.Note` and `g_items[]` are filled from `seen[]`.

Everything else reads `g_items[]`: the wheel's slices (`CarriedKinds`, line 380, used by `vr_wheels.cpp` line 126),
`WantKind` (line 385), the slot lookups (line 309 and `vr_slots_logic.cpp` `Table::Find` line 58), and the uid chosen
for an ask (`dkcar::UidOf` / `LastKinds::Pick`, line 558). `ItemByUid` (lines 488 to 498) also walks inventory 0 only,
so `EquipUid` answers "-2 not carried" for a partner.

To count the partner under its own kind: in the loop at line 186 take `r == 1` items too, with
`number & ~512` and the same `+ 398`, and mark them (a new `bool left` in `dkcar::Item`, `vr_carried_logic.h`
line 20). Then three places must know the mark: the spares loop (a partner may be counted, but see section 3 on
emptying it), `UidOf` / `Pick` (a marked item cannot be equipped by uid, section 2), and `ItemByUid`.
That is the patch-over. Section 3 makes it unnecessary for the wheel.

## 2. What happens if the port asks the game to equip the partner

It does not come to the right hand.

- By uid: `sub_8217FE10(character, item)` reads the item's number 513; bit 0x100 is clear, so it calls
  `sub_823238D0(rpg character, uid, 513 >> 8 = 2, 1, 1, 0, 1)` (0x8217FF3C). That selects the item IN INVENTORY 2
  (`sub_8232AAD0(inventory 2, uid, ..)`), where it already is selected, and answers 1. The right hand is untouched.
  So the answer 1 would look like success and nothing would change.
- By number (`sub_8217FF98(character, 1)`): the first item of number 1 in inventory 0, never the partner.

So the pair has to be put away first. Two ways, both leave the partner in inventory 0 **with a new uid** (the way
back sets + 628 to 0 before adding it), so it must be looked up again by kind (number, + 398):
- the calls the port already has, two ticks: equip the empty hands (`sub_8217FF98(character, 0)`: the gun's + 164
  runs `sub_8232D880`), next readout, then `UidOf(number, magazine)` and `EquipUid`;
- or one tick: call `sub_8232D880(r3 = right item + 896, r4 = s16 character + 368, r5 = rpg character, r6 = 0,
  r7 = right item)` ourselves, re-read inventory 0, `EquipUid`. Not yet called by the port anywhere: unproven.

## 3. The root fix: the pairing never takes another kind while `gun.one` is on

**Do not skip the pairing altogether.** The port draws the hidden left record as "the magazine in the left hand"
(`vr_one_gun.cpp` lines 769 and 782 to 788, `dkgunmodel::kLeftMagazine`; `vr_gun_model.cpp` line 341). No left item
= no magazine in the left hand at all, for every pistol. (It also means that today, with an SO2 partnered to a .50,
that "magazine" is cut out of the SO2's model `[hypothesis: not followed through vr_gun_model.cpp]`.)

**Safest: one hook at the start of `sub_8232D4E0`, same kind or nothing.**
- A same-kind spare is in inventory 0 (same + 320, same + 398, another uid): write its uid to `*r3` (right item
  + 896) and run the game's function. Its step 2 takes exactly that item, by uid, with no other test; steps 3 (first
  item of the number) and 4 (the clone) are never reached.
- None: return without running it. Nothing moves to inventory 2, nothing is cloned, no other kind leaves the wheel.
  The cost: no magazine picture while there is no spare gun of that kind (there is no magazine to take from the hip
  then either; what is lost is the gun's own magazine shown in the palm after an eject, DRK-025).
- Only for numbers 1 and 4 (the pistols and the SMG). **Number 7 is left alone**: the Darkness guns are two
  different definitions paired on purpose (`forceequipright` / `forceequipleft`).

What the function's callers need from it: nothing is returned (`sub_82327B80` and `sub_822DD0F8` go straight on to
`sub_8232C360`; the per-tick caller branches away at 0x82195844). What relies on a left item existing:
- the per-tick re-pair at 0x821957AC: with no left item it calls the right gun's + 228 (`sub_827AAB08`, an empty
  function for the Gun class) and then `sub_8232D4E0` **every tick**: the hook must be cheap and must not log there;
- the record refresh at 0x82195848 and the way back `sub_8232D880`: both simply find nothing;
- the game's own secondary fire: already off with `gun.one`;
- step 6 of the pairing (`sub_82329ED8` when a number 1 gun's magazine is not full) is skipped in the "nothing"
  case: the port does its own reload and the game's swap never ran in our runs (note 2026-11-30b);
- the port: the magazine picture (above), nothing else found.

**DRK-015, the extra pistols.** The only copy of a gun on this road is step 4, inside `sub_8232D4E0`. With the hook
the game never gets there, so if the extras are those clones they stop `[hypothesis until a run counts inventory 0
over several switches]`. Correction to my first file: the `permanent` branch in the way back is NOT a clone: the
item's + 184 is "return + 398" (`sub_822DBFC8`) and + 192 is "store + 396" (`sub_8232C430`): it refills the returning
gun when no other gun of its number is left. Why step 3 found no usable partner although other number 1 guns were
carried is not established; it skips items with + 580 bits 0x00080000 or 0x8 set (0x8 is set by the select,
`sub_8232AD58`). One read would show it: + 580 of every inventory 0 pistol right after a switch.

The sketch (the style of `vr_holsters.cpp`; it could live there, next to `Inventory()` and the item offsets):

```cpp
// sub_8232D4E0(r3 = &right item + 896 (the remembered left uid), r4 = the owner's object number, r5 = the RPG
// character, r6, r7 = the right item): the game's pairing. With one gun the partner is a spare of the same KIND
// (number and magazine size) or nobody: never another kind (it would leave the wheel), never a clone (DRK-015).
DECLARE_REX_FUNC(sub_8232D4E0);

REX_HOOK_RAW(sub_8232D4E0) {
  const uint32_t left_uid_at = ctx.r3.u32, rpg = ctx.r5.u32, right = ctx.r7.u32;
  const uint32_t number = right ? REX_LOAD_U32(right + kItemNumber) : 0u;
  const bool ours = g_on == 1 && dkgun::OneGunOn() && left_uid_at != 0u && rpg != 0u &&
                    (number == 1u || number == 4u);               // never the Darkness guns (#7)
  if (!ours) { __imp__sub_8232D4E0(ctx, base); return; }
  const uint32_t invs = REX_LOAD_U32(rpg + kRpgInvList);
  const uint32_t inv0 = ListAt(base, invs, 0u, kMaxInvs), inv2 = ListAt(base, invs, 2u, kMaxInvs);
  // a partner is already there (a level loaded with the pair out): the game's own road, untouched
  if (inv2 != 0u) {
    const uint32_t l2 = REX_LOAD_U32(inv2 + kInvItems);
    if (l2 != 0u && REX_LOAD_U32(l2 + 4u) != 0u) { __imp__sub_8232D4E0(ctx, base); return; }
  }
  const uint16_t mag = REX_LOAD_U16(right + kItemMag);
  const uint32_t right_uid = REX_LOAD_U32(right + kItemUid);
  const uint32_t list = inv0 ? REX_LOAD_U32(inv0 + kInvItems) : 0u;
  const uint32_t n = list ? REX_LOAD_U32(list + 4u) : 0u;
  uint32_t spare_uid = 0xFFFFFFFFu;
  int16_t best = -1;
  for (uint32_t i = 0; i < n && i < kMaxItems; ++i) {
    const uint32_t it = ListAt(base, list, i, kMaxItems);
    if (it == 0u || it == right || REX_LOAD_U32(it + kItemNumber) != number || REX_LOAD_U16(it + kItemMag) != mag) continue;
    if (REX_LOAD_U32(it + kItemUid) == right_uid) continue;
    const int16_t rounds = static_cast<int16_t>(REX_LOAD_U16(it + kItemRounds));
    if (rounds > best) { best = rounds; spare_uid = REX_LOAD_U32(it + kItemUid); }
  }
  if (spare_uid == 0xFFFFFFFFu) { ++g_pair_none; return; }        // no spare of this kind: no partner (called every tick: no log)
  REX_STORE_U32(left_uid_at, spare_uid);                          // step 2 of the game's function takes this item, by uid
  ++g_pair_same;
  __imp__sub_8232D4E0(ctx, base);
}
```

Two readouts (`pair.same`, `pair.none`) and a switch (`pair.kind`, default 1) make it testable live. The inventory 2
guard also covers the two Jackies (each call carries its own RPG character in r5).

## What is still needed beside the hook

- The readout's spares: with the hook the partner is always a gun of the held kind, sitting in inventory 2, so it is
  not counted (two 1911s carried = 0 spares at the hip, although the picture shows a magazine). Count it (section 1),
  but keep the old caution from dossier 6o: a left gun written to 0 is thrown away by the game and the re-pair runs
  (now harmless: same kind or nothing, but untested). Until a run shows what happens, take from inventory 0 spares
  first and leave the partner 1 round.
- A level loaded with a different-kind partner already in inventory 2 keeps it until the gun is put away once.

## The run that decides it

b101 + the hook, NY3_Mansion, a 1911, a .50 and an SO2 carried (one each):
1. .50 out: `holster.inv` shows inventory 2 EMPTY, the wheel has all three kinds, `pair.none` rising.
2. Give a second .50: put away, take out: inventory 2 = `#513` with [x/8], the wheel still has three kinds.
3. Ten switches round the wheel: the count of inventory 0 + 2 items stays the same (DRK-015). The same ten on b101
   without the hook must grow, or the test proves nothing.
4. `dk_reload.py` and the eject (`dk_parts.py catch`) with and without a same-kind spare.

## NOT established

- Where exactly the extra pistols are made (step 4 is the only copy found on this road; who else calls the copy
  routine `sub_82332D48` was not listed).
- What the left hand's body animation does with no partner (it may stop holding an invisible pistol; not read).
- What the game does when the partner's rounds reach 0 under the hook.
- Whether anything else (a cutscene, a script) expects number 1 to have a left gun.
- The sketch is not compiled.
