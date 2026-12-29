# An app that places enemies and items in the game: exact spot, pose, facing, what wakes them `SH2-185`

Order: 9009
From: the ideas repo, `games/all-games.md` (<https://github.com/TefMeister/mod-ideas/blob/main/games/all-games.md>), copied 2026-12-29
Shared: yes

`[raw]` · `[looks doable]` for a figure put on a spot in SH2, `[not judged]` for the rest

> "i really need an app/program, that lets me add enemies to the game and place them in exact spots, for example a mannequin in sh2 to hide behind a table, where a player doesn't suspect one to be. it would need to let me use various poses that the game already uses, like a zombie lying down next to a wall in re2 and have functionality options to set for example - wake up after player has closed door x. i would need to be able to rotate the enemies facing direction. and now i thought about a grander app, that lets me place items from the game world and the ones we make, into the game world and shape them how i need to, like placing a box of ammo on the table for example and i need it to work in SH2 first, i somehow think a ue5 game would be easiest to get started witj for such a program"

Verbatim record: [`inbox/2026-12-29-sh2-an-app-that-places-enemies-and-items.md`](../inbox/2026-12-29-sh2-an-app-that-places-enemies-and-items.md)

**Silent Hill 2 first (Tefa).** One app, two kinds of things: enemies (a pose the game already has, the way it faces, what wakes it, e.g. door x has been closed) and items (the game's own and ours, moved, turned and shaped, e.g. a box of ammo on a table).

**What it'd take (read from our own SH2 notes 2026-12-29, nothing run for this idea):**
- Already seen working on the pretend headset: a Lying Figure and a Mannequin made by the game's own spawner, woken and put at a chosen spot (SH2 notes 2026-12-03 and `realenemy.py` of 2026-12-25). Only kinds whose spawner is loaded in that part of the game; any kind anywhere is not checked.
- Already there: a free camera in SH2 for Enhanced VR Presence (`SH2-105`).
- Not checked: holding an enemy in a chosen pose, waking it by a door, an item that stays taken after a save and a load, a changed size.
- Found by two web searches: no such app for SH2 and no finished one for Unreal games; spawners exist for single games.
- Unreal games share how things are made and moved, so much of it could carry over to other Unreal games; the poses, the wake-ups and the item lists are each game's own. RE Engine games need a game half of their own.

**Goes with:** `SH2-148` (more enemies), `SH2-149` (the mannequin behind the table), `SH2-151` (the handgun in the opening room), all for The Twisted Nightmare profile (`SH2-146`).

---

_Other categories appear as they arrive. Nothing is missing; they just haven't been needed yet._
