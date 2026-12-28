# Where the running game keeps the current level's name (for remembering world spheres per level)

2026-12-28, the static reader beside a live session. The game was not touched.

## The answer

**The world object the server runs holds the bare name at +456, as a string object.** From the player's character on the
server side (what the port's `sub_8211C540` hook gets):

```
world = u32(character + 636)        // the port reads this already (vr_heads_react.cpp, kObjWorld)
data  = u32(world + 456 + 4)        // string object: +0 its function table (0x82065568), +4 its data; data may be 0
head  = u16(data)                   // 0x8000 = wide, 0x2000 = empty, 0x4000 = shared text, low 13 bits = a use count
name  = data + 2                    // one byte a letter, ends with a 0; good only if (head & 0xA000) == 0
```

It reads for example `NY3_Mansion`: no folder, no ending. `[inferred-static 2026-12-28]`

**On the drawing side** `character+636` is the client's world, and +456 is not filled there as far as I saw. Both worlds have
the level's file name one step further, with its ending:

```
map  = u32(world + 432)             // the level's data (table 0x82070780); 0 when no level is loaded
text = u32(map + 16 + 4)            // same string layout: "NY3_Mansion.XW"
```

So a reader that must work on both sides uses +432, and cuts everything from the last dot. `[inferred-static 2026-12-28]`

## How sure, and from what

- `sub_8247DB98` (the server's "load this level", table offset 808, called only from the level change `sub_8247BD58`) copies the name
  it is given to world+456 as nearly its first act, makes the level data object, puts it at world+432 and has `sub_82342760` store
  the same name at +16 of it, adding `.XW` when there is no ending. **Read in full.**
- The name handed in went through "file name without folder and ending" (`sub_821F9910`) first, so `campaignmap('NY3_Mansion')`
  and a load of a saved game end in the same bare name.
- What the game then does with it fits: it builds `Worlds/` + name + `.*.XW`, and from the same name and the spawn mask
  `%s_%08X_Load` + `.XDF`. The game's own files are called exactly that (`NY1_Consite_00001010_Load.XDF`) `[measured: the file names]`.
- The client's copy: `sub_8249C5F0` makes its own level data object, `sub_823455E0` reads the name into +16 from what the server
  packed, and stores it at world+432. **Read.**
- The string layout was read from the string class's own functions (get text, is it narrow, set, clear).
- **Not seen live.** Not read: whether the letters' case is always the same. The console jump keeps the case it was typed with.
  **Compare without case, and save the key in lower case.**

## Things to mind when reading it

- **Read it on a game thread, inside a hook** (the end of the `sub_8211C540` hook will do), and copy it out. The string is freed when
  the level changes, so another thread could read freed memory.
- It is empty from the start of a level change until the load begins, then already set while the level is still loading. A
  character existing at all is the sign that the level is up.
- A new level can mean a new character and world: read the chain afresh each time, never keep the pointers.
- **The same place comes back with other spawns** (the files show 00001010, 00001020, 00002010 ... for one name). The walls are the
  level's own file, so spheres on walls and furniture should go by the name alone. If a sphere has to belong to one visit, the
  spawn mask is `u32(server world + 488)`; the file names use it with `& 0x000FFFF0`. `[inferred-static 2026-12-28]`
- One level is called `campaign`; the game skips its own memory report for it. Probably the main menu's
  background `[hypothesis]`.

## Fallback without a name

Not needed if the chain holds. If it does not: `sub_8247DB98` itself can be hooked; its r4 is the name's string object on entry.

## The one live check

With `NY3_Mansion` up: read the server chain and the +432 chain. Expect `NY3_Mansion` and `NY3_Mansion.XW`. Then load another
level and read again: both must change.
