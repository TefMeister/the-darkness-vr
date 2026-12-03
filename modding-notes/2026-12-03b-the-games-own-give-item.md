# The game's own "give an item by name", why giveall gives nothing, and a test switch (2026-12-03, `/pd`, Fable, static)

`[ID DRK-024]`. **The game was not launched; nothing here has been run.** Tools: `dev-archive/tools` (`fn.py`,
`xref.py`, `vt.py`, `callers.py`) on the unpacked image.

## 1. The pick-up-by-name function `[inferred-static 2026-12-03]`

**`sub_8218B4C0(r3 character, r4 a, r5 b, r6 template name (char*), r7 sender's object number, r8, r9)`** is the
character's "pick up the item of this name". It needs `[character + 396]` (the ClientData) and hands the name to the
RPG character's pickup `sub_82323198([character + 656], name, ..)`. Six callers, three of them independent uses
that agree on the meaning (which is why this is more than one read):

| caller | what it is | a, b | the name |
| --- | --- | --- | --- |
| `sub_822BCD28` | the pickup object in the world | 1, 1 | the pickup's own item name (object + 2400) |
| `sub_8214D938` (two places, 0x8214ECA8 and 0x821515FC) | the character's message handler: how a level script gives an item | 0, 0 and msg + 8, msg + 4 | the message's text (msg + 40), sender msg + 12 |
| `sub_82126828` at 0x82127854 | the cheat `giveall` (control command 35) | 0, 0 | see section 2 |
| `sub_8213FA18`, `sub_82186D30`, `sub_8218CC80` | not read further | 1,1 / 0,0 / 0,0 | |

- `b != 0` also selects the item (in the body: `r27` non-zero sets the "select it" flag) `[inferred-static]`.
- What `a` does beyond being passed on as a flag was **not** read. `r8` is 0 at every caller; `r9` is 0 at all but one.
- NOT established: what the function answers (r3) on a name the level does not hold; whether an item whose model is
  not in the level's archives draws or crashes. Hence the "long" list = the five templates every story level's
  `_Common.XDF` holds (note 2026-12-03, section 5).

## 2. `giveall`, and why it gave nothing in the run of 11:10 `[inferred-static 2026-12-03]`

- `sub_82126828` is the character's handler of the client's network commands (24 kinds by a jump table at
  0x82126A38). One kind is the control command; numbers 32..61 go through a second table at 0x821273D4.
  **35 = `giveall` = 0x82127854** (the earlier note could not find it: it is a table jump, not a compare).
- What it does when let through: for every comma-separated name of the character's own text at **character + 1432**
  (the level kit, from the character's template) it calls `sub_8218B4C0(character, 0, 0, name, (s16)[character + 368],
  0, 0)`; then the same for `weapon_Ancient_1` and `weapon_Ancient_2` (unless inventory 0's first entry already has
  item 7); then it sets some ClientData flags (the Darkness powers, + 7164 / + 7656 / + 7659 / + 7660) and calls
  `sub_82187A20(character, name, 0, 0, 0)` for the 15 `ai_darkling_*` names at 0x82A472C0 (the darklings).
- **The gate:** every cheat in that table starts with the character's table slot **+ 324**, and goes on only when it
  answers non-zero. In every character class's table (11 tables hold this handler) slot + 324 is `sub_825B75B8` =
  `li r3,0; blr`. So in the shipped game every one of those cheats is switched off; `summon` in the same handler
  prints "Summon is cheat protected." through the same check. That matches the run: `giveall` ran and the inventory
  stayed the same `[measured 2026-12-03, n=1, note section 4]`.
- The diagnostic that would show this reading is wrong: if b072's `give.item 1` (which makes giveall's own call)
  answers and `holster.inv` does not change, the pickup itself refuses, not the gate.
- `sub_825B75B8` is a shared "return 0"; hooking it would change other classes' answers too. Not touched.
- Seen beside it: `summon` (0x82127D58) makes an object by name 96 units ahead of the character through the server's
  table slot + 588 (name, 4x4, owner ..): the game's "create an object by template name". A lead, not used.
- Other numbers in the table (for the unlock-everything job): 55..59 `givedarknesslevel1..5`
  (`sub_821A8CF0(ClientData + 7668, n - 55)`), 60 / 61 the demon arm levels, 34 flips bit 0x200 of ClientData + 10240
  (most likely `noclip`, registered as 32: not matched one to one, `[hypothesis]`).

## 3. Port b072: the give switch `[compile-verified 2026-12-03]`, rules 21 of 21 `[verified-numerically 2026-12-03]`

`src/vr_give.cpp` + `vr_give_logic.cpp` (`tests/give`), called from the holsters' game-tick hook (so it needs the
holsters on, their default). It makes giveall's own call with the name on borrowed guest stack.

- `DK_GIVE=long` (or `all`, table numbers, names, mixed): once per player character, 4 s into a level, one item every
  250 ms. Unset = off.
- Live: `give.item <n>` (1 weapon_ShgCombat, 2 weapon_ShgRiot, 3 Weapon_Automatic, 4 weapon_SMG, 5 weapon_Tactical,
  6-7 weapon_OW_Rifle_1/2, 8-10 weapon_Revolver_01..03, 11-12 weapon_Ancient_1/2, 13 weapon_Heligun, 14
  weapon_nailgun); `give.set 1` = the five long guns, `2` = all 14; `give.select 1` = as a pickup (selected).
  Readouts: `give.text`, `give.answer`, `give.given`, `give.waiting`; the log's `[GIVE]` lines.
- Test copy `build-test-b072` (cloned from b071), saved `give items/v0.1.0-b065`. The installed build is unchanged.

## 4. The first run (the next `/lm`)

`build-test-b072`, the pretend headset, NY3_Mansion: `give.item 1`, then read `give.text`, `holster.inv` (a new
number), the wheel; equip it (`holster.want <number>`), then the log's `[TWO] in the right hand` line = the
shotgun's class, and DRK-024's two-hand checks on a real long gun. Then `give.item 4` and `3` for the SMG and the
rifle classes. A crash on a give = that template is not in the level: note which.
