# Gameworld Blueprint: an app that places enemies and items in the game: exact spot, pose, facing, what wakes them `SH2-185`

Order: 9009
From: the ideas repo, `games/all-games.md` (<https://github.com/TefMeister/mod-ideas/blob/main/games/all-games.md>), copied 2027-01-01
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

**A first shape, asked by Tefa 2027-01-01: the game paused, a camera that flies through walls, and the app as a marker.** "so the app is just a way to show you what you need to work on, like a really cool and interactive marker": things and characters put down and turned with the game's real models, plus when each appears and what sets it off, in numbered steps ("1 pick up the key 2 that makes a mannequin spawn in the next room behind the table"). The app does not have to make everything work by itself; it writes down what Tefa showed, and Claude builds what the list cannot do yet. Verbatim record: [`inbox/2027-01-01c-sh2-placing-app-as-a-paused-fly-through-marker.md`](../inbox/2027-01-01c-sh2-placing-app-as-a-paused-fly-through-marker.md)

**What that shape would take (from what Unreal games have in general and our SH2 notes; nothing run for it):**
- Pausing and a free camera that ignores walls are built into Unreal; whether SH2 lets both run together with our windows on top is not checked.
- The game only keeps the rooms near James loaded, so a camera far from him flies through empty or rough places. James would have to be carried along with the camera, or moved to each area first. Not checked.
- A figure shown while paused stands in one frozen frame of a pose; that is enough to show a hiding pose, not a movement.
- What the marker writes is the places list that exists (`sh2vr_places.txt`, ids PL-001 upward), with the steps linked by id. The spot, the facing, a pose and the wake-ups the list already knows work at once; anything new becomes a job for Claude.

**A simple copy of the levels to work in, no game running `SH2-237`** `[raw]` · `[not judged]` (Tefa 2027-01-01): "have the game world in like a builder app, it doesn't have to look like the game, it just has to have the floors, furniture, maybe not even walls all that much or a very simplified versions of walls and floors, no ceiling is needed, just the bare basics so i can still unterstand where i am". With the makers' own enemy spots shown in it.
**What it'd take (nothing run for it):** not photographs: the game's own list of what stands where, read out once per area. Two ways, neither tried on SH2: (a) from the running game through the connector, every placed thing's spot, turn and outer size, drawn as plain blocks; (b) from the game's files on this PC with a public unpacking tool, the real shapes, put together in Blender. (a) first: blocks are enough to know the room. The copy stays on this PC, never uploaded (it is the game's own layout). It also ends the catch that only the rooms near James are loaded.

**Take the game's own enemies off their spots `SH2-238`** `[raw]` · `[not judged]` (Tefa 2027-01-01): "i ahve to also be able to remove original enemies from their spots and be able to mark that down somehow".
**What it'd take (nothing run for it):** a "gone" line in the places list naming the makers' spot; our plugin then stops that one from appearing. We know how the game makes its enemies appear (SH2 notes 2026-12-03, 2026-12-29c); stopping one chosen spot, and it staying so after a save and a load, is not checked.

**The name is Gameworld Blueprint (Tefa 2027-01-01), and four more wishes the same day:** it marks everything in the game world that can be moved or changed; bigger or smaller can be shown; things collide, "so i cannot place a med box half way inside the tabletop ... so you don't have to guess later on if anything is floating above a table by choice or sunken and clips through by accident"; "all the litter and little things still have to be shown, even if in gough cubes"; the window is laid out like the Enhanced VR Presence app, its buttons and sliders reused as far as they fit; improved by using it. Verbatim record: [`inbox/2027-01-01f-sh2-gameworld-blueprint-name-collision-litter-evp-layout.md`](../inbox/2027-01-01f-sh2-gameworld-blueprint-name-collision-litter-evp-layout.md)

**Tefa's go and two answers, 2027-01-01:** "the blocks are fine as long as they resemble the game world enough for me to actually understand what it is and where i am"; "i need some sort of a marking system like 3d model marker app has right now"; "please build the first version of the app" (after the window working on SH2 that day has finished). Verbatim record: [`inbox/2027-01-01e-sh2-placing-app-blocks-marking-and-the-go-to-build.md`](../inbox/2027-01-01e-sh2-placing-app-blocks-marking-and-the-go-to-build.md)

Verbatim record of both: [`inbox/2027-01-01d-sh2-placing-app-simple-copy-of-the-levels-and-removing-enemies.md`](../inbox/2027-01-01d-sh2-placing-app-simple-copy-of-the-levels-and-removing-enemies.md)

**The collision layer over everything the player can reach `SH2-239`** `[raw]` · `[not judged]` (Tefa 2027-01-01): "would it theorethically be possible to mark the whole game world and draw the collision layer over every wall and object that the player can reach and leave everything that is out of player reach?"
**What it'd take (nothing run for it):** the game carries two things that answer this, both seen by name in the first read-out (2027-01-01) and neither read yet: its own walking map (where a figure can stand and go: everything else is out of reach), and each shape's own collision body (simpler and truer than the outer box the first version draws). Reading those two out is the work; whether the connector reaches them is not checked. Verbatim record: [`inbox/2027-01-01g-sh2-blueprint-collision-layer-over-what-the-player-can-reach.md`](../inbox/2027-01-01g-sh2-blueprint-collision-layer-over-what-the-player-can-reach.md)

**Goes with:** `SH2-148` (more enemies), `SH2-149` (the mannequin behind the table), `SH2-151` (the handgun in the opening room), all for The Twisted Nightmare profile (`SH2-146`).

---

_Other categories appear as they arrive. Nothing is missing; they just haven't been needed yet._
