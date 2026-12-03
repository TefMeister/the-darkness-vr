# Reader: when the pick-up-by-name refuses (2026-12-03, static; nothing run)

From: the static reader for the live session. Read with `fn.py`, `vt.py`, `xref.py` on the unpacked image; scratch in
`~/github-backups/staging/the-darkness-vr/itemtree.py`. Measured = bytes read from the image (type names, table
slots). Everything about what the code does at run time is `[inferred-static 2026-12-03]` unless marked.

## 1. `sub_82323198(rpg, name, &mergeflag, a!=0, &out, ownNumber, b!=0, sender)` refuses (returns 0) when

1. **The name has no template.** `sub_82332D48` looks it up in the level's `RPGTEMPLATES_EVAL` (through the server,
   `CWServer_Mod`). Not found: it makes a plain `CRPG_Object` stand-in, no crash.
2. **It is not an item.** It walks the object's type chain for `CRPG_Object_Item`. The stand-in's chain is
   `CRPG_Object > CReferenceCount > CObj` (measured from the image), so **an unknown name is a clean 0**.
3. **Player plus a flagged item:** the character is player-controlled (ClientData + 10386 != -1) and item + 716 has
   bit 0x40. What 0x40 means: `[hypothesis]` "not for the player".
4. **The item's own accept (table + 120) says 0.** Item, Weapon, Gun, Rifle and ShotGun always say 1. Weapons first pick
   up their ammo template (item + 784) the same way. An answer of 2 means "used up": the function returns 1 and adds nothing.
5. **No inventory for its number:** (item + 320) >> 8 is outside the list at rpg + 24, or that slot is empty.
6. **Bit 0x08000000 of item + 580** while not merging.

There is no "inventory full" check and no network or authority check.

**Already carrying the same number (item + 320):**
- **a = 0:** it merges. A weapon's + 112 moves the rounds and spare magazines across and answers 1. **No new entry
  appears**: holster.inv shows only the rounds.
- **a != 0:** the new item **replaces** the old one in its slot (`sub_82329898`).

## 2. Where the item lands

`[[rpg + 24] + 24][number >> 8]` is the inventory. Its item list is at + 24. The add itself is `sub_823294A0` /
`sub_8219B6A0`. These are **the same offsets the port's `holster.inv` reads** (`kCharRpg 656`, `kRpgInvList 24`,
`kInvItems 24`). If the item is not in inventory 0 or 2 (number >> 8), the readout will not show it.

## 3. `a` and `b`

- **`a != 0`:** selects it through `sub_82323678`, and replaces a same-number item instead of merging.
- **`b`:** passed to the accept (stops the pick-up effect) and drives the caller's switch-to logic.
- **`r9 != 0`:** skips that switch-to block. **`r8` is not used.**

## 4. What `sub_8218B4C0` answers

- **0** when ClientData is missing, or refused.
- **1** for "used up", or for item + 580 bit 0x04000000.
- **Otherwise 1 only if the sender is > 0 and nothing was put back into `out`**: a new item, or a merge. A
  non-merging duplicate answers 0.

**give.answer cannot tell success from refusal. Count holster.inv instead.**

## Side find (measured)

The item classes are: Weapon > Gun / Rifle (> Ancient) / ShotGun (> ShotGun_Pit) / MiniGun (> Drill) / PhysControl /
Flashbang / AngelusChain, plus Ammo, Melee, Throw, Pickup, Collectible and Pager. Tables: Weapon 0x8206BE48, Gun
0x8206F578, Rifle 0x8206C490, ShotGun 0x8206DFF0.
