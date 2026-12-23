# The Darkness: ammunition, the "reload" and what a hand reload would hook (2026-11-29, static)

From: the background reader of the live session of 2026-11-29 (`[ID DRK-015]`, follows `[ID DRK-004]`).
Code reading only: the game was not launched, nothing was attached, no game or build file was changed.
Tools: `dev-archive/tools` (`fn.py`, `g.py`, `xref.py`, `img.py`), flat reads of the unpacked image, a strings-only
look at `Content/Registry/Sv.xcr`. Follows dossier 6j, 6k, 6m.
Every claim is `[inferred-static 2026-11-29]` unless tagged otherwise. `[measured]` = bytes or constants read from a
file. Nothing here has been run.

## 0. The short version

- The ammunition lives in the **weapon item**, not in the ClientData (CD). The CD fields are copies made every tick.
- **CD + 0x1BC4 (7108) is the magazine of item slot 0, CD + 0x1BC6 (7110) the magazine of item slot 2.** Slot 0 feeds
  held-item record A, slot 2 record B (same function, same items). Yesterday record B turned out to be the left pistol,
  so **+ 0x1BC4 is the RIGHT pistol's magazine and + 0x1BC6 the LEFT one's**: the opposite of what the notes say.
  The b048 test line "left grip + left trigger: CD + 0x1BC4 must not go down" watches the wrong counter.
- A shot takes rounds off in `sub_82325CA8` (item + 396).
- There are **two different "reloads"** in the code, chosen by the weapon's template flags:
  1. **magazine reload** (item + 872 spare magazines): the reload animation's event sends message 4333 and
     `sub_8232C140` fills the magazine at once;
  2. **gun swap** for `throwawayonempty` guns: no reload at all, the empty gun is thrown away and a spare gun of the
     same kind comes out of the inventory. The reserve is then "spare guns", not rounds.
  Which one the player's pistols use is template data and was NOT settled (the strings in `Sv.xcr` point at the swap,
  `[hypothesis]`). One live read settles it (section 6).
- The game does both by itself when a magazine reaches 0 (every tick, in `sub_82193C90`), and on the pad's reload
  button (bit 0x80).
- Least-risk plan that works in either case: keep the game from ever seeing "0 rounds" on the player's gun (hold the
  last round back in `sub_82325CA8`), block the trigger ourselves while "empty", and on the hand gesture write
  item + 396 = 0 once: the game's own automatic reload or swap then runs, with its own bookkeeping.

## 1. Where the ammunition lives

The item (class `CRPG_Object_Weapon` and its children, pistols = `CRPG_Object_Gun`, vtable 0x8206F578):

| Field | Meaning | Read from |
| --- | --- | --- |
| item + 396 (s16) | rounds in the magazine; 0xFFFF / negative = the "no limit" coding | `sub_8232C408`, `sub_82325CA8`, `sub_8232C140` |
| item + 398 (s16) | magazine size (0xFFFF = never drawn from) | `sub_822DBFC8` (vtable + 184), `sub_8232C140` |
| item + 400 (u16) | shots since the last reload (+1 per shot, 0 on reload) | `sub_82325CA8`, `sub_8232C140` |
| item + 872 (s32) | spare magazines | `sub_8232C428` (vtable + 188), `sub_8232C140` |
| item + 876 (s32) | most spare magazines allowed (-1 = no limit) | `sub_8232C438` (vtable + 284 adds), `sub_8232C460` |
| item + 868 (u8) | bit 0x40 = "reload asked for" (`sub_8232C2C8` sets, reload clears); bit 0x80 = trigger held | |
| item + 552 | rounds one shot uses (handed down as r7 of `sub_82325770`) | dossier 6j |
| item + 880 / + 884 | sounds: reload / out of ammo (`SOUND_RELOAD`, `SOUND_OUTOFAMMO` are read in `sub_8232B7F0`; which is which `[hypothesis]` from use) | |
| item + 320 | weapon type number; bit 0x200 marks the left-hand clone (type 1 and 513 are treated as one family in `sub_82327C50`) | |
| item + 328 | weapon class; 3 = the kind that is swapped, not reloaded (`sub_8211C540`, `sub_82193C90`) | |
| item + 584 | `flags2` (dossier 6k table): 0x02 throwawayonempty, 0x04 nolastthrowaway, 0x10 cloneattachitem, 0x40 noammodraw, 0x1000 permanent, 0x2000 drainsdarkness | |

Small vtable entries of the Weapon class: + 176 `sub_8232C058` "can reload" (r5 = 1 asked by the player: spare > 0 and
magazine not full; r5 = 0 automatic: spare > 0 and magazine 0; a non-player owner with 0 spares is given one), + 180
`sub_8232C408` (r5 = 0 rounds, r5 = 1 spare magazines), + 184 size, + 188 spare magazines, + 192 `sub_8232C430` set
rounds, + 200 "a shot was fired" (Gun: `sub_822DD178` -> `sub_82325CA8`), + 204 `sub_8232C140` reload, + 112
`sub_8232C488` merge a picked-up gun of the same type (rounds and magazines), + 148 / + 152 save and load (rounds and
spare magazines are in the save).

"Slot" = inventory number of the character's RPG object (`[char + 656]`): `sub_82324460(rpgchar, n)` gives the item
selected in inventory n. Slot 0 = the weapon, slot 2 = the second hand's item (its own item object, with its own
+ 396 and + 872).

The CD copies, all written by `sub_82193C90` (the character's per-tick refresh, r25 = character, r24 = CD) at
0x82196534..0x82196710:

| CD field | Value |
| --- | --- |
| CD + 7108 (0x1BC4, u16) | slot 0 item, vtable + 180 (r5 = 0): its magazine |
| CD + 7110 (0x1BC6, u16) | slot 2 item (slot 1 when slot 2 is empty), vtable + 180: its magazine |
| CD + 7146 (0x1BEA, s16) | **the reserve shown**: slot 0 item's spare magazines; when that is 0, the number of items of the same type in inventory 0 minus 1 (= spare guns) |
| CD + 7113 (u8) | bit 0 / bit 1: slot 0 / slot 2 magazine is under 0.45 x magazine size (low-ammo mark) |
| CD + 9996 / + 10012 (u16) | another magazine copy per slot (0 / 2), written after each shot and reload message (`sub_82162060`, `sub_8214D938`) |
| CD + 10064 / + 10104 | the flags byte of record A / B (dossier 6m), filled from the slot 0 / slot 2 item's + 580 in the same block |

The HUD (`sub_8216DC68`, the number formatter calls) prints CD + 7108, CD + 7110 and CD + 7146. No code stores to
CD + 7108 / 7110 except that copy: **writing the CD does nothing, write the item.**
The earlier "held word" CD + 0x1BE8 = 0x00820000 is two 16-bit fields: + 7144 = 0x0082 and + 7146 = 0 (reserve 0 at
that moment) `[inferred from the layout]`.

Left and right: record A's flags byte and CD + 7108 come from the same slot 0 item, record B's and CD + 7110 from the
slot 2 item. With yesterday's result (record B answered empty = the left pistol gone, `[reported]`), slot 2 / B /
CD + 7110 = left, slot 0 / A / CD + 7108 = right.

## 2. The shot

`sub_82325770` does not touch the count. It hands "rounds to use" on: r7 -> vtable + 272 `sub_8232C670` (r8) ->
`sub_82325530` (r8) -> vtable + 200 with r4 = rounds. For a Gun that is `sub_822DD178` -> **`sub_82325CA8`(r3 = item,
r4 = rounds, r7 = owner object number, r8 = play the fire animation)**: item + 400 += 1; unless the size is 0xFFFF or
`noammodraw`, item + 396 -= r4, not below 0.
Before that, `sub_82325E70` refuses the shot when item + 396 == 0 (unless input 4 or `drainsdarkness`), and
`sub_8232D030` with an empty magazine goes to the dry branch (0x8232D118: sound item + 884).

## 3. The reload

### 3a. Magazine reload (weapons that are NOT `throwawayonempty`)
1. Start, by button: `sub_8211C540` at 0x8211E510. Rising edge of button bit **0x80** in CD + 1064 (the pad action
   RELOAD = `press(button3)`; bits: primary 1, secondary 2, jump 4, crouch 8, button0 0x10, button1 0x20, button2
   0x40, **button3 0x80** `[measured: the constants in `sub_823FF1D0`]`). It takes inventory 0's selected item only,
   asks vtable + 176 (r5 = 1) and + 188, refuses `throwawayonempty`, asks `sub_821BA620(CD + 4384, 1)`, then sends
   the animation graph (CD + 64) an impulse (5, 2) with `sub_8219C6F8` and sets CD + 4352 = 0.
2. Start, automatic: `sub_82193C90` at 0x82194308, every tick, slot 0 item: vtable + 176 (r5 = 0) true (magazine 0,
   a spare magazine) and not `throwawayonempty` -> the same impulse (5, 2). **So the game reloads by itself on empty.**
3. The reload animation's event comes back two ways, both end in **message 4333** to the character (msg + 4 = slot):
   `sub_8215DE18` (event type 7, number 1: always slot 0) and `sub_8219E0B0` (an animation-graph effect with
   parameters slot, 2).
4. Message 4333 (`sub_8214D938`, case at 0x82153850 `[measured: jump table]`): item = `sub_823244D8(rpgchar, slot)`,
   then vtable + 204 = **`sub_8232C140`(item, owner number)**: asks + 176 again; magazine = size, spare magazines
   - 1, **at once, whole magazine** (rounds left in the old magazine are lost); clears item + 868 bit 0x40; sound
   item + 880; item animation 36; message 4355 for a player owner. Then CD + 9996 or + 10012 is refreshed.
- "Reloading" as a state: no flag of its own was found in the item beyond + 868 bit 0x40; the button branch is
  blocked while the animation graph's record (through CD + 64, vtable + 48) has s16 + 60 == 25 `[hypothesis: 25 = the
  reload state]`. CD + 4352 and CD + 7248 are tick stamps of the "cannot reload / empty" hint, CD + 4348 a byte
  beside them; not followed further.
- Pair or separate: each slot's item has its own magazine and spare magazines; message 4333 carries the slot, so the
  data can reload either hand alone. The button and the automatic start only look at slot 0.

### 3b. Gun swap (`throwawayonempty` weapons, class item + 328 == 3)
- The reload button does NOT reload them: `sub_8211C540` jumps past, and for class 3 calls **`sub_8218C4E0`(char,
  CD)**: needs items in slot 0 AND slot 2, and for each whose magazine is under its size looks for another gun of the
  same family in inventory 0 (`sub_8232A4A0`) and starts the swap (animation impulses; the old item gets flags2
  0x400000 unless `permanent`).
- Automatic: `sub_82193C90`, 0x82194EF0..0x82195598: when a hand's item has 0 rounds and 0 spare magazines the same
  search and swap is started for that hand (left: 0x82194FE0, the new item's number goes to `[CD + 100] + 220`,
  impulse 7 through `sub_8219C760`; skipped while CD + 408 & 0x2400 or CD + 404 & 0x400).
- `sub_82329ED8` removes empty `throwawayonempty` items that are not the selected one (`nolastthrowaway`: only when
  another of the type is left).
- So here each hand has its own magazine, swapped **separately**, and both hands draw on **one shared pool of spare
  guns** (inventory 0), which is what CD + 7146 shows.

### 3c. Which of the two the pistols are
**Settled 2026-11-30 and 2026-12-23: the swap kind (dossier 6o, 6t's neighbour of 2026-12-23).** Was:
Not settled. For the swap `[hypothesis]`: `Sv.xcr` has the flag strings
`unique+throwawayonempty+nolastthrowaway+cloneattachitem+autopickup+nocivzone` near the gun and SMG templates
`[measured: strings only, the file's records were not decoded]`; the live pistol's flags carry `nomerge` (6k), so a
picked-up pistol stays its own item; `sub_82327C50` treats type 1 / 513 with `throwawayonempty` specially.

## 4. What a mod would hook

(a) Block the game's own reload:
- Button: we own the pad mapping; do not send pad "button3" (bit 0x80 of CD + 1064) while a gun is out. Note the same
  bit is read in two more places of `sub_8211C540` (0x8211C7B4 with an object in CD + 7196 -> `sub_8217DE60`, and
  0x8211CCE4 -> message 4175); what those do was not read.
- Automatic (both kinds) fires only on "0 rounds". Least-risk block: a hook on **`sub_82325CA8`** for the player's
  slot 0 item: when item + 396 - r4 would be <= 0, call the original with r4 = 0 (the animation and the shot counter
  still run) and raise our own "empty" flag; the controls layer then holds the trigger back. The game never sees 0,
  so neither 0x82194308 nor the swap block starts. Cost: the HUD shows 1, not 0, while "empty" (the round is not
  lost: see b).
- Other gates, more reach, less sure: `sub_8232C058` (vtable + 176) answered 0 for the player covers the button, the
  automatic magazine reload and `sub_8232C140` itself, but not the swap; `sub_8218C4E0` returned early blocks the
  button swap.

(b) "Magazine full now" on our trigger, on the game thread (inside a hook that already runs there):
- **Preferred: write item + 396 = 0 once** (after dropping our "empty" flag). The game's next tick does its own
  automatic reload or swap: the reserve, the HUD, the save data and the sounds stay the game's. No call from our side.
  (The one round held back is thrown away with the old magazine or gun, as the game does.)
- Alternative, magazine kind only: deliver message 4333 {+0 = 4333, +4 = 0} to the player's character through its
  vtable + 84 (what `sub_8215DE18` does), or call `sub_8232C140(item, s16 char + 368)`.
- Raw alternative: item + 396 = item + 398 (no reserve used, no animation): fine as a test cheat, not as the feature.
- Always fetch the item fresh (`sub_82324460([char + 656], 0)`): after a swap slot 0 holds another item object.

## 5. Side question: one pistol, two magazines

- The HUD still prints both magazines (CD + 7108 and CD + 7110) whatever is drawn; nothing in the count path looks at
  the held-item records or at `gun.one`.
- If the pistols are the swap kind: only the left gun's CURRENT magazine is out of reach (one magazine); the spare
  guns are a shared pool, so not "half the ammunition". If they are the magazine kind: the left item's own spare
  magazines (item + 872) are out of reach too.
- To use the left gun's rounds: at our reload, move them (right item + 396 += left item + 396, capped at the size) and
  leave the left item at 1 round. **Never write the left magazine to 0**: the automatic swap would then draw a spare
  gun into the hidden hand and use up reserve. Taking the slot 2 item out altogether (so the game holds one gun) was
  not looked for.

## 6. NOT established

- Whether the player's pistols are `throwawayonempty` / class 3 (swap) or reload by magazine. One live read of the
  slot 0 and slot 2 items settles it: item + 584, + 328, + 320, + 396, + 398, + 872, + 876.
- That slot 0 is the right hand: by the chain in section 1 only; one shot with each trigger while watching CD + 7108
  and CD + 7110 proves it.
- Whether holding the magazine at 1 has any side effect (low-ammo mark at CD + 7113 only, as far as read).
- Whether writing 0 starts the swap when the left hand is hidden and its record answered empty (the swap code reads
  the items, not the records, so it should; unrun).
- What the swap animation does to the controller-driven hands and to `gun.one` / the dock (a new item object appears).
- `sub_8232A4A0` (the search for the next gun), `sub_8219B860`, `sub_821BA620`, the meaning of animation state 25,
  CD + 4348 / 4352 / 7248, the `RELOADTIME` key, the two other users of button bit 0x80: not read.
- The `Sv.xcr` records were not decoded (strings only), so no magazine sizes or per-template flags are given.
- Seen in passing, not followed: console command names `giveall`, `nextweapon`, `prevweapon` at 0x8208065C / 0x82080720
  / 0x8208072C (for the unlock-all job).
