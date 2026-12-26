# Two different guns out at once: what the game itself does (DRK-065), read statically

From: the background reader of the live session of 2026-12-26. Static only: the generated code
(`dev-archive/tools`: `fn.py`, `g.py`, `callers.py`, `vt.py`), the unpacked program's strings, and `Sv.xcr` through
`dev-archive/tools/registry/tab.py`. **The game was not launched, nothing was attached, nothing run.**
Speaks to dossier 6j (slot 0 / slot 2), 6m, 6n (records A / B), 6o (ammunition), and board rows DRK-065 and DRK-015.

Every claim is `[inferred-static 2026-12-26]` unless tagged otherwise. `[measured]` here means read from a file today
(the registry or the program's strings), never from the running game.

## The short answer

**Yes. The left hand's gun is its own item with its own weapon definition; it is not a mirrored copy of the right
one.** The game picks it by one rule only, "another carried item with the same item NUMBER as the right-hand gun",
and makes a clone of the right gun only when it finds none. Since every pistol-class gun has number 1, a 1911 in the
right hand with a .50 (or SO2, or a revolver) carried is already a mixed pair by the game's own code. And the game
ships one pair of two different weapon definitions on purpose: the Darkness guns (below).

A pistol with an SMG (number 1 with number 4) is NOT something the game does by itself, but the road it uses has a
side door that takes any item (section 4).

## 1. Where record B's model comes from

- `sub_82324460(rpg character, n)` returns **the selected item of inventory n** (inventory + 60 = mode: -1 -> the uid
  at + 56, -2 -> none, else the uid at + 68; then `sub_8232A800` finds the item by uid). So the fire path's "slot 0"
  and "slot 2" (6j) are simply **inventory 0 and inventory 2**. The left gun = the selected item of inventory 2.
- **`sub_821922E0(character, slot, -1)` fills the records.** Slot 0: `sub_821D3BD0(CD + 9760, item + 424)`; any other
  slot: `sub_821D3BD0(CD + 9872, item + 424)` with the item = `sub_82324460([character + 656], slot)`. Record + 42 is
  therefore item + 466 (the item's own model number, as in 6j), + 50 is item + 474, + 59 is item + 483. Beside it, per
  hand: item + 580's low byte -> CD + 10064 (A) / + 10104 (B); item + 376 / 380 / 384 / 388 -> CD + 10066.. (A) /
  + 10106.. (B); item + 638 -> CD + 7172 (A) / + 7174 (B).
- **It is refreshed by itself every tick:** in `sub_82193C90` at 0x82195848, when the left item's + 466 differs from
  CD + 9914, the game calls `sub_821922E0(character, 2, -1)`.
- So record B is never derived from record A or from the right gun's template. It follows whatever item sits selected
  in inventory 2.

## 2. How an item gets into inventory 2 (the game's pairing)

**`sub_8232D4E0(r3 = &right item + 896, r4 = owner's object number, r5 = rpg character, r6, r7 = the right item)`.**
Three callers:
- `sub_82327B80` = the + 160 entry (equip) of `CRPG_Object_Gun` (table 0x8206F578);
- `sub_822DD0F8` = the + 160 entry of `CRPG_Object_Rifle` (0x8206C490) and of `CRPG_Object_Ancient` (0x8206C5B0);
- `sub_82193C90` (per tick) at 0x82195840.
The two equip entries call it only when the right item has **flags2 (item + 584) bit 0x10 = `cloneattachitem`**. The
shotgun class's + 160 (`sub_82302DA8`) and the weapon base's (`sub_8232C360`) never call it.

What it does, in order:
1. Message 4310 to the owner; **bit 0x04000000 of the answer must be set**, and inventory 2 must exist, else nothing.
   (Bit 26 is `dualwieldsupported`'s place in the character flag table `[hypothesis]`; see "not established".)
2. If `*r3` (right item + 896, the remembered left uid) is not -1: look that uid up in inventory 2, then in inventory 0.
   Found in inventory 0 and not the right item itself: taken out of inventory 0 (`sub_823296F8`) and used as the left
   gun. **This path compares nothing but the uid: no number, no class, no flag.**
3. Else `sub_8232A2A8(inventory 2, right uid, right number | 512, ..)`, then `sub_8232A2A8(inventory 0, right uid,
   right number, ..)`: the first other item with **the same number (item + 320)**, not flagged (+ 584 bit 0x80, + 580
   bits 0x00080000 / 0x8), a non-`permanent` one preferred. It is used only if it has `cloneattachitem`.
4. Nothing found: **the right item is cloned** (its own + 8 object's + 20 entry, `sub_82332D48`), the clone's rounds
   (+ 396) copied from the right gun.
5. The chosen item gets **+ 483 = 23 (the bone), + 474 = 1 (the attach point), number |= 512, flags2 |= 0x80000000**,
   and is added to inventory 2 (`sub_823294A0`).
6. Only when the right number is 1 and its magazine is not full: `sub_82329ED8(inventory 0, rpg character, -1)`.
7. `sub_8232AB48(inventory 2, right number | 512, rpg character, r6)` selects **by number**, then
   `sub_8232AD58(inventory 2, owner)`; the left uid is stored back to `*r3`.

The way back, `sub_8232D880(&right + 896, owner, rpg character, _, right item)` (from the gun's + 164
`sub_82327BE0`): finds the left gun in inventory 2 **by number** (right number | 512, `sub_8232A168`), takes it out,
copies + 483 / + 474 from the right item, clears the 512 and the 0x80000000, **sets its uid to 0** and adds it to
inventory 0 (a new uid is given there). The same block sits in the per-tick code at 0x82195598..0x82195798 and runs
when **the right item's class (+ 328) is 6 (a long gun) and a left item exists**. This is where "the uid changes
whenever the game shuffles its two-gun hands" (note 2026-12-23) and "#513 / #516" (note 2026-12-22c) come from.

Per tick as well (0x821957AC): right item with `cloneattachitem`, class 3, number not 7, + 324 == 1, and no left
item -> the pairing is run again (after an empty left gun was thrown away).

## 3. The data: which guns pair `[measured 2026-12-26, Sv.xcr]`

flags2 bit order, from the program's name table at 0x82069D28..0x82069E80 (checked against the pistols' live value
0x49017 of 2026-11-30 and the template's text): 0 unique, 1 throwawayonempty, 2 nolastthrowaway, 3 notselectable,
**4 cloneattachitem**, 5 nomuzzle, 6 noammodraw, 7 internal, 8 forceshellemit, 9 grabbableobject,
**10 forceequipright, 11 forceequipleft**, 12 permanent, 13 drainsdarkness, 14 autofjuff, 15 transcendinventory,
16 autopickup, 17 nopickupflash, 18 nocivzone, 19 forcesave.

| template | number | class | cloneattachitem | grip type | its own gun animation graph |
| --- | --- | --- | --- | --- | --- |
| 1911_01 / _02 / _02_PLAYER | 1 | gun | yes | 1 | AG2Weapon_Gun1911 |
| GUN_50CAL, Mauser | 1 | gun | yes | 1 | AG2Weapon_Gun |
| SO2 | 1 | gun | yes | 2 | AG2Weapon_SO2 |
| the revolvers | 1 | gun | yes | 3 | AG2Weapon_Revolver |
| SMG, SMG_SILENCED | 4 | gun | yes | 4 | AG2Weapon_SMG |
| **ANCIENT_1** | 7 | ancient (template_assault), max 38 | yes, + forceequipright | 11 | AG2Weapon_Darkness01 |
| **ANCIENT_2** | 7 | ancient (template_shotgun), max 8, singleshot | yes, + forceequipleft | 11 | AG2Weapon_Darkness02 |
| shotguns, rifles | 20, 21, 13, 14, 9, 10 | shotgun / rifle | **no** | 7..12 | their own |

**The Darkness guns are the game's own pair of two different weapon definitions, one forced right and one forced
left**, both number 7. So "two different guns out" is a shipped state of this engine, not something we would be the
first to make it do. `forceequipleft` is read in `sub_82182388` (0x821835C8..) and `sub_8214D938`.

Item keys that exist per hand `[measured, the program's strings at 0x8206A088..]`: `SOUND_CAST_PLAYER_LEFT`,
`SOUND_CAST_PLAYER_RIGHT`, `SOUND_CAST_LEFTITEM_PLAYER`. They are keys of the ITEM, so each gun brings its own.

## 4. Could record B be pointed at a different weapon, and what follows

Writing record B (CD + 9872) alone would only change the picture, and the per-tick refresh (section 1) puts it back.
The lever is **which item is selected in inventory 2**; then everything below follows the item by the game's own code:

- **Model, bone, attach point:** `sub_821922E0` (section 1).
- **Its own ammunition:** the rounds are the item's (+ 396 / + 398); CD + 0x1BC6 is the per-tick copy of slot 2 (6o).
- **The left trigger:** the game's secondary fire (pad LT; our `vr_quest_controls.cpp` already sends it when `one_gun`
  is off). The shot itself arrives from the character's animation events: `sub_8215DE18` sends message 4152 with
  slot 2 (several event kinds, e.g. 0x8215E0E8), and `sub_82162060` -> `sub_82323DB8(.., slot 2, ..)` activates
  **whatever item is selected in inventory 2**. `sub_8211C540` presses only slot 0 directly and releases slot 2
  (`sub_82323EA8`, 0x8211E014). So the left shot's TIMING belongs to the character's animation, its EFFECT (projectile,
  damage, spread, sounds, rounds) to the left item.
- **Sounds:** the left item's own keys (section 3) `[hypothesis: not followed in code]`.
- **Animations:** each gun plays its own graph (slide, bolt). The character's side takes values per hand (CD + 7172
  for A, CD + 7174 for B, from item + 638; `[hypothesis]` that this is the grip type), which fits a body posed per
  hand. In VR the arms are ours anyway.

## 5. Designs, cheapest first

**A. Two different pistols (any two number 1 guns): the game already does it.**
Needs only port work: (1) show record B while LG is held with a second gun chosen (`gun.one` conditional); (2) let LT
through then; (3) say WHICH pistol is the left one: a hook at the start of `sub_8232D4E0` that writes the wanted uid
to `*r3` (right item + 896) before the game looks; to change it while paired, `sub_8232D880` first, then
`sub_8232D4E0`; (4) the hand reload, the last-round hook and the eject must tell the left item from the right (today
they follow the right item). Note that with `gun.one` the left item is still in inventory 2, only not drawn: for A
the second gun is already "there" every time a pistol is out.
Unknown: nothing blocking seen statically. Needs read 1 below.

**B. A different class 3 gun on the left (SMG with a pistol, either way round).**
The uid door of `sub_8232D4E0` (step 2) takes any carried item. Three places then go by the RIGHT gun's number and
miss a left gun of another number, and each needs our hand:
- step 7's select (513 asked, the SMG is 516): after the call, `sub_8232AB48(inventory 2, left number | 512,
  rpg character, 0)` + `sub_8232AD58(inventory 2, owner)`; or the port's own `EquipUid` (`sub_8217FE10`: number >> 8
  = 2 selects by uid in inventory 2);
- the put-away `sub_8232D880` will not find it: the left gun would stay in inventory 2 (and in the hand) after the
  right one is holstered. Call it once more with the LEFT item passed as r7 (it then finds itself), and write
  + 483 = 22, + 474 = 0 back afterwards (it copies those from r7);
- the per-tick re-pair (0x821957AC) after the left gun is thrown away empty would pull a pistol, or a clone of the
  right pistol, into the left hand: the same hook on `sub_8232D4E0` must refuse while our own choice is active.
One hook on `sub_8232D4E0` (three callers, all arguments in registers) carries all of it.
Unknown: the body animation with two grip types; the SMG's rate of fire under LT (its shots are timed by the
character's animation events, a pistol's graph may give one shot a press); the HUD; a checkpoint save with #516 in
inventory 2 under a pistol. Needs the experiment 6 below.

**C. A long gun in the right hand and a pistol in the left.** The game takes the left gun away every tick while the
right item's class is 6 (0x82195598), the long guns have no `cloneattachitem` (their equip never pairs), and the
body's long-gun animations are two-handed. Three things to defeat instead of one. Last.

**Not recommended:** drawing and firing a second gun entirely by ourselves outside inventory 2: the shot, the rounds
and the sounds all hang on "the selected item of a slot".

## 6. Live reads that settle it (for the main session)

1. **Mixed pistols are native:** 1911 in hand, a .50 or SO2 given, `gun.one 0`: `gun.model_a` (CD + 9802, u16) and
   `gun.model_b` (CD + 9914, u16). Different numbers = design A is only un-hiding. Also the #513 item's + 398
   (8 or 12, not 7).
2. **The remembered left uid:** right item + 896 (s32) = the + 628 of the #513 item in inventory 2.
3. **The Darkness guns:** #7 out, `gun.one 0`: `gun.model_a` / `gun.model_b`, and the inventory 2 item: number 519,
   + 398, + 584 (bit 0x800 = forceequipleft expected). Two different definitions in the hands, shipped.
4. **The gate:** on BOTH player-kind characters (6v), the word at [ClientData + 0x10] + 0x2B4: bit 0x04000000.
5. **Grip type per hand:** item + 638 (u16) of a 1911 (expect 1), an SMG (4), a revolver (3); CD + 7172 and
   CD + 7174 (u16) with a pair out.
6. **The one experiment for B** (a write, needs `DK_GWRITE=1`): 1911 in hand, an SMG carried; write right item + 896
   = the SMG's uid; put the gun away and take it out again. Then read: inventory 2's items (a #516?), inventory 2
   + 60 and + 68 (what is selected), `gun.model_b`, CD + 0x1BC6 (30?). Expected by this read: the SMG sits in
   inventory 2 as #516 but is NOT selected (so not drawn) until selected by uid.

## Seen on the way

- **DRK-015 (the extra pistol after a switch):** the pairing clones the right gun when it finds no usable second
  item of that number (step 4), and the way back gives the returning gun a new uid; the `permanent` flag (the
  player's 1911_02_PLAYER has it) has its own branch there (inside 0x82195624..0x82195798 and inside `sub_8232D880`, the test of flags2 bit 0x1000) that calls the item's + 184 /
  + 192 when no other gun of that number is left in inventory 0. A lead for where the third pistol is made
  `[hypothesis]`; our forced switch need not be the cause.
- With `gun.one` on, the left Darkness gun (ANCIENT_2, the shotgun-like one) is presumably hidden too, by the rule
  "hide B whenever both records hold a model" `[hypothesis, from note 2026-11-29b; read 3 shows it]`.

## NOT established

- That a mixed pistol pair has ever been SEEN: no kept log shows `model_a` different from `model_b` (the kept `[GUN]`
  lines are all 124 / 124 or 1021 / 0). Read 1.
- What message 4310 answers. If bit 0x04000000 is `dualwieldsupported`, this read disagrees with the 2026-11-14 dead
  end (the flag cleared live, the pair still came out). Possible reasons, none checked: the flag was cleared on one
  of the two player-kind characters only; or the gun was not really unequipped in that test.
- The left trigger's press, from the pad bit to the animation event (the animation graph side was not read).
- What item + 638, + 376..388 and + 324 are by name; what `sub_82329ED8` does in step 6; what the item's + 228 entry
  returns in the per-tick re-pair.
- Whether anything else reads "inventory 2's number = the right number | 512" (the HUD, the save).
- Nothing here was run.
