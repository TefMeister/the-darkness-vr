# Question K: the stick presses (DRK-085) and the journal's tabs (DRK-087)

Static reading only, 2026-12-28; nothing was run. Every line under "Read" is `[inferred-static 2026-12-28]` unless it carries another
tag; guesses are marked `[hypothesis]`. Menu data: `Content/Gui/CubeWnd.xcr` and `CubeInv0.xcr`, decoded with
`dev-archive/tools/registry/xcrdec.py`. I read the loose files' little-endian copy; the game draws its menus from a packed copy
(modding-notes 2026-11-12b and 2026-11-19), so page names and links are as good as those two copies are alike. The code facts are not
affected.

## Short answers

- **K1.** With Tefa's layout on, neither stick press reaches the game at all. The only thing they do is open the wheels, in one place:
  `Opener::Step` in `vr_wheel_logic.cpp`. Take the two openers out there and nothing else changes. In the game's own layout the right
  press is "aim" (a toggle that slows walking to 40 % and moves the camera's zoom), so the dash must take the raw bit and never pass it on.
- **K2, the last tab.** The game already remembers half of it. It reopens on DARKNESS after DARKNESS and on INVENTORY after INVENTORY; only
  MAP is forgotten, because the map page wipes both marks. Something new in the bag or a new power overrides it. The whole fix is one
  remembered number and one page name swapped in a command text that already passes our hook.
- **K2, the tabs.** The game's INVENTORY page IS the journal: missions, quest items, collectibles, letters, with the guns on the same
  page. So Tefa's four tabs are: our own gun page (DRK-084) as INVENTORY, the game's MAP, the game's DARKNESS, and the game's INVENTORY
  page renamed JOURNAL. The page order can be changed from our side with three small hooks; the title strip has three fixed places in
  code, so four titles need a strip of our own.

---

## K1. The stick presses (DRK-085)

### Read, our side

| Press | What the port does with it, layout on |
| --- | --- |
| left stick click (raw 0x0040) | opens the left gun wheel (greyed, "LEFT HAND: NOT YET"); let go closes it |
| right stick click (raw 0x0080) | opens the right gun wheel; let go picks |

- `QuestControls::Step` forwards neither press, in a level or in menus. The pad's left stick click it does send (`pLS`) is crouch, made
  from the right stick pushed down. The pad's right stick click (aim) is never sent.
- A search of every port source for the two bits finds only `vr_wheel_logic.cpp` line 8 and `vr_bridge.cpp` line 140. The second is the
  bridge's own words `ls` / `rs`, which press the game's pad directly and do not pass the wheel.
- With `DK_VR_QUEST_CTL=0` the old map (`RemapXr`) passes both presses through untouched: crouch and aim. Leave that alone.

### Read, the game's side

- Default bindings are set in `sub_820E8A10`. In the usual layouts (move on the left stick) key 166 is crouch and key 167 is aim; in the
  two swapped layouts they change places. 166 = left click and 167 = right click fits the pad's button order and the controls page.
- **Left click = crouch**, a toggle: `togglecrouch()`.
- **Right click = aim**, a toggle: `cmd(sv_toggleweaponzoom())`, command 54, handled in `sub_82126828`, which calls `sub_821281F0`.
  - The state is a byte in the player's data at +10096: 1 on, 3 going off, 2 off (0 also counts as on). Its clock is at +10100, 0.1 s long.
  - While on, the walking stick is held to 0.4 of its range (`sub_821A72A0`, `sub_821A6928`).
  - The camera function `sub_821570E8` blends by the same state and clock. That it is the field of view is `[hypothesis]`.
  - `sub_82198138` (a weapon function) also reads the state; not followed.
- No quick turn exists: the text "quickturn" is not in the program, and the binding list has no such action.

### The change

In `vr_wheel_logic`:
1. `Settings`: add `bool stick_click = false;` and offer it as `wheel.sticks` (0 = the presses open nothing).
2. `Opener::Step`: `rs` and `ls` become `s.stick_click && ...`. B held is a separate branch and is not touched.

Lost: the left gun wheel has no other way in. It is greyed today, so nothing usable goes. When the left hand gets its wheel it needs a
new opener.

To go with it: the comment at the top of `vr_wheel_logic.h`; the stick tests in `tests/wheel/test.cpp` (lines 38 to 48 and 111) run with
the setting on, plus two new ones with it off. Two test scripts open the wheel by the right stick and must hold B instead:
`dk_wheel.py` line 78 and `dk_dc.py` line 192 (`dk_slots.py` already uses B).

For the dash (DRK-047): raw bit 0x0080 is then free. Read it beside `dkwheel::NotePad` in `vr_bridge.cpp` and keep it out of the pad.

---

## K2. The journal (DRK-087)

### Read: how it is built

Three menu pages in `CubeWnd.xcr`, each with its own class in the program:

| Title on screen | Page name | Class | Fill (table +232) | Keys (table +28) | Left goes to | Right goes to |
| --- | --- | --- | --- | --- | --- | --- |
| INVENTORY | `Mission_Item` | `CMWnd_CubeMenu_Mission_Items` | `sub_823C14C0` | `sub_823C5C40` | nothing | `Map` |
| MAP | `Map` | `CMWnd_CubeMenu_Map` | `sub_823C6120` | `sub_823C6548` | `Mission_Item` | `Darklings` |
| DARKNESS | `Darklings` | `CMWnd_CubeMenu_Darklings` | `sub_823C7BB0` | `sub_823C8EA8` | `Map` | nothing |

(Offsets are from the bases 0x8207BD18, 0x8207BE88 and 0x8207BFE0, which I set so the three tables line up.)

- The left / right links are in the menu data. In levels whose name holds `DEMO` the code skips the map itself.
- Page keys are the D-pad's left and right in every layout (179 / 177); on arrival they are codes 226 / 227. Up is 224, down 225.
- **The title strip is code**, `sub_823C2B58`, shared by all three pages: INVENTORY at the left, MAP in the middle, DARKNESS at the
  right. The texts are constants at 0x82077C38, 0x82077C48 and 0x82077C54, each turned to wide text by `sub_82788968`. MAP is
  hidden in DEMO levels and DARKNESS until the first power is owned.
- **What each page holds:**
  - INVENTORY: the player's journal list (player data +7048, 44 bytes an entry: name +0, description +8, item id +20, flags +30, picture
    name +32, count +40). `sub_821910D8` rebuilds it from what is carried, each time the journal opens. Plain items, collectibles and
    letters go in the text list; guns and ammunition go in a second list drawn as pictures. Missions are plain items here: the text
    table has `ITEM_MISSION_MAIN_...` and `ITEM_MISSION_SIDE_...`.
  - MAP: the level's list of places.
  - DARKNESS: the powers owned and the darklings, with their descriptions.

This list is also a ready source for the gun page (DRK-084): flag 8 and flag 16 are the two gun groups, flag 32 is ammunition with its
count. Which guns fall in which group is `[hypothesis]`: 8 is drawn with one shared picture (`journal_Guns`), 16 with the item's own.

### Read: how it opens, and what it remembers

Opening is in `sub_8211C540`. It rebuilds the list, then picks the first page:

1. an item is marked to be shown (player data +7052 is not -1): `Mission_Item`;
2. else a power (+7661 differs from +7660) or a darkling entry is new: `Darklings`;
3. else +7054 is -1 and +7056 is not: `Darklings`;
4. else `Mission_Item`.

+7054 and +7056 are the row last lit on the item page and on the darkness page. Each page writes its own row and sets the other to -1
when it is built. **The map page sets both to -1**, so rule 4 follows and the journal opens on INVENTORY.

These marks are in the player's record, so they survive closing. A separate page number exists in the menu object (+43008: 4 item page,
2 map, 1 darkness), but the menu's own drawing sets it back to -1; it is no use for this.

The 2026-11-12 run opened on `Darklings` three times out of three `[verified-live 2026-11-12, simulator, n=3]`. Rules 2 and 3 explain
that `[hypothesis]`.

### Plan, step 1: remember the last tab

One new small file (say `vr_journal.cpp`), one number `last` (0 none, 1 item page, 2 map, 3 darkness):

1. Hook the three fill functions `sub_823C14C0`, `sub_823C6120`, `sub_823C7BB0`: call the original, then set `last`. This is certain to
   see every page, however it was reached.
2. In our hook on `sub_8277B388` (`vr_devmenu_unlock.cpp`), when the text is
   `deferredscriptgrabscreen("cg_cubeseq('fromgame'); cg_rootmenu('X')")` with X = `Mission_Item` or `Darklings`, and `last` names another
   page: destroy the text given (`sub_821F8AD0`) and run ours with `RunOwnText`, both already used in that file.

Three things to get right:
- **`RunOwnText` comes back through the same hook.** Swap only when X differs from the page wanted, or it never ends.
- **DARKNESS only if owned:** bit 0 of player data +7660. Otherwise a new game started in the same run opens a page the game hides.
- **MAP not in DEMO levels.**

**A choice inside it:** Tefa's words are "it must remember the tab that was closed", so the plan lets the remembered tab win over the
game's own jump to something new. Nothing is lost by that: the marks for "new" are cleared only when their page is built, so the new item
or power is still picked out the first time its page is opened. A setting (`journal.new_first`, off) keeps the game's way within reach.

Keeping it across a restart of the game is one line in our settings file, if wanted.

### Plan, step 2: the tabs in Tefa's order

Wanted: INVENTORY, MAP, DARKNESS, JOURNAL.

**From data alone: no.** The menu data can link pages differently, but edited loose menu files were not what the game showed
(modding-notes 2026-11-12b), and edits in memory must fit the old text's length. A new page also needs a class in the program.

**The order, from our side:** hook the three key functions. The key is `u32[r4 + 4] & 0x1FF`, a press when bit 0x8000 is clear.
- On `Darklings`, right: run `cg_rootmenu("Mission_Item")`.
- On `Mission_Item`, right: swallow it (return 0, as the game does itself). Left: run `cg_rootmenu("Darklings")`.
- On `Map`, left: our gun page.

The game runs those same two commands from these same functions in DEMO levels, so the calls are known to be allowed there.

**The titles:**
- *Rename only:* the constant at 0x82077C38 has room for 15 letters, so `JOURNAL` fits. The strip then reads JOURNAL, MAP, DARKNESS,
  in the game's order, with the lit title correct. That plain text without the game's `§L` mark draws as it stands is `[hypothesis]`.
- *Four titles in Tefa's order:* the three places and which one lights are fixed in `sub_823C2B58`. Blank the three texts in a hook on
  `sub_82788968` (compare r3 with the three addresses) and hang our own strip over the page, drawn the way the wheels are.

**Suggested order of work:** step 1 now, with the rename; the page order and our own strip together with DRK-084's gun page, since until
that page exists the first tab has nothing to show.

### Found on the way: an older five-page journal

`CubeInv0.xcr` holds OBJECTIVES, INVENTORY, PHONEBOOK, COLLECTIBLES and MAP pages, and their classes are still in the program with real
code. The command `cl_invmenu("mission_objectives")` is registered. Do not build on it yet: the game's text table has no objective names
(missions became items), so the page is probably empty `[hypothesis]`. It is a different kind of window too, closed with
`pause(0); cmd_forced(closeclientwindow)`.

---

## Live checks, cheapest first

1. **No new build, `DK_CMD_LOG=1`, a level, one minute.** Open the journal, turn to each page, close it there, open it again; read the page
   name in the `[CMD]` line. Expected once nothing is new: closed on INVENTORY gives `Mission_Item`, on DARKNESS gives `Darklings`, on MAP
   gives `Mission_Item`. Any other result means the opening rule is misread: stop before building.
2. **In the same run:** which control turns the page in Tefa's layout. The game wants the D-pad there and our plain pad sends none, only
   the sticks. If the left stick does not turn pages, that is a fault of its own. Note too whether `cg_rootmenu("Map")` shows up as a
   `[CMD]` line (nothing in the plan needs it).
3. **No new build:** `DK_DEVMENU_GAME_CMD=cg_cubeseq('fromgame'); cg_rootmenu('Map')` through the pause menu's doorway: does the map come
   up properly as a first page?
4. **The K1 build:** each stick pressed for 0.6 s in a level: `wheel.opens` stays the same. B held: it goes up by one and picks as before.
5. **The step 1 build:** close on each of the three tabs and reopen, twice each; then once with a new item just picked up.
6. **Optional, a throwaway level:** `DK_DEVMENU_GAME_CMD=cg_clearmenus(); cg_cubeside(1); cl_invmenu("mission_objectives")`, to see whether
   the old objectives page holds anything.

## Not read

What marks an item "to be shown" (+7052 is copied from the inventory object, +84); how the map page picks its places; whether the marks at
+7054 / +7056 go into a saved game; how the stick becomes a menu direction.
