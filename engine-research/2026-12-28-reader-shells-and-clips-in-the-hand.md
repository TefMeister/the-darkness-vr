# Shells, clips and loose rounds in the left hand (DRK-069 part 1), static reading

2026-12-28, the static reader. Nothing was run; no game file is in this folder. Read = seen in the recompiled code or in
the game's own packs. Guessed = marked `[hypothesis]`.

## The short answer

| Gun | What the game has | Can it be shown? |
| --- | --- | --- |
| Revolver (all three models) | **six whole rounds inside the gun's own model, each its own bone (6 to 11)** | yes, exactly the way b109 draws a magazine |
| Combat shotgun | a small model of its own, `Shg_Combat_Shell`: a whole closed shell | yes, by a new but short step (section 3) |
| WW1 rifle, Mauser | no clip and no round anywhere; only empty rifle and pistol cases | five or ten cases in a row can stand in; a true clip has to be ours |

- Tefa's settled decision on DRK-069 (2026-12-27: "small model of our own, use our gen setup please to make them") is
  not changed by this. The game's own pieces are ready now and can stand in until ours exist; whether they are good
  enough to stay is Tefa's call after a picture.
- The way in for a separate model needs **no opening of the closed list**: the game puts eleven case models on it in
  every level, for the cases that fly out of the guns, and the program that draws them can draw any number of copies at
  any places in one go.

## 1. What single ammunition the game ships

All in `Models\Weapons\`, read out of the level packs. Units = world units (about inches). `[inferred-static 2026-12-28]`

| File | Bytes | Length x width | Shape | In |
| --- | --- | --- | --- | --- |
| Shg_Combat_Shell.xmd | 52,672 | 1.92 x 0.80 | rim at x -1.01 .. -0.95, then a straight body (0.69 wide) to a flat closed end at +0.91 | 32 of 35 levels |
| Ass_Tactical_Shell.xmd | 43,164 | 1.60 x 0.35 | bottle neck, open mouth at +0.81: an empty case | the same 32 |
| Ass_Automatic_Shell.xmd | 30,057 | 1.29 x 0.36 | bottle neck, flat end at +0.73 | the same 32 |
| Gun_50cal_Shell.xmd | 21,714 | 1.05 x 0.42 | straight | the same 32 |
| Gun_1911_Shell.xmd, Smg_Shell.xmd | 17,906 / 16,555 | 0.72 x 0.37 | straight, the same shape in two files | the same 32 |
| Gun_SO2_Shell.xmd | 24,412 | 0.63 x 0.30 | straight | the same 32 |
| Shg_Combat_ShellSP.xmd | 114,040 | eight shells side by side, 1.0 apart, bones 1 to 8 | the intro's spilled shells (`ITEM_TUNNEL_SHELLS`) | NY1_Tunnel only |

- The three levels without them: SUB_Canal, SUB_Fulton, NY3_End. The WW1 levels (OW1, OW2) have all seven.
- None of the seven has a skeleton or an attach point. One surface each; the shotgun shell is painted with the shotgun's
  own texture (`SHG_COMBAT`).
- **No stripper clip, no loose rifle or pistol round with a bullet, no speed loader** among the packs' 833 models. Searched
  by name: shell, casing, case, clip, bullet, cartridge, round, ammo, mag, box, pickup, debris. A clip under a name that
  says nothing would have been missed.
- Pick-ups: `Models\Pickups\ammo.xmd` (16,785 bytes) is only in the 8 multiplayer levels, and the only ammunition pick-up
  templates in Sv.xcr are multiplayer ones (`OBJECT_MP_AMMO_SHGCOMBAT`, `_REVOLVER`, `_SMG` ...). Single player has
  none. `ww1_cannonammo_01/02` are the cannon's.

**What each gun throws out** (`SUMMON_SHELL_TYPE` in Sv.xcr -> `SHELL<n>` of the template `SHELLMANAGER`):

| Gun | Type | Model |
| --- | --- | --- |
| 1911 | 9 | Gun_1911_Shell |
| .50 pistol, **Mauser** | 0 | Gun_50cal_Shell |
| SO2 pistol / **revolver** | 2 / 3 | Gun_SO2_Shell |
| SMG | 6 | Smg_Shell |
| **combat shotgun** / riot shotgun | 5 / 4 | Shg_Combat_Shell |
| assault rifle, **WW1 rifle** | 1 | Ass_Automatic_Shell |
| tactical rifle | 10 | Ass_Tactical_Shell |

## 2. The four guns

**Revolver: its own rounds.** `[inferred-static 2026-12-28; bones, points and their ties read]`
- Skeleton of 14: 0 and 1 the frame, 2 the hammer, 3 the crane, 4 the cylinder (child of 3), 5 the ejector star and rod
  (child of 4), **6 to 11 the six rounds (children of 5)**, 12 and 13 carry no points.
- Each round: 44 points, x 1.70 .. 2.83 (1.13 long), 0.34 thick, flat at both ends. Pivot = the middle of its back end:

| Bone | 6 | 7 | 8 | 9 | 10 | 11 |
| --- | --- | --- | --- | --- | --- | --- |
| y | 0.00 | -0.38 | -0.38 | 0.00 | 0.38 | 0.38 |
| z | 1.98 | 1.76 | 1.32 | 1.10 | 1.32 | 1.76 |

- The same six bones with the same numbers are in gun_revolver_01, _02 and _03.
- So: lend the left record as b109 does, fold every bone but the wanted rounds, move those into the palm. A palm holding
  "the rest" (Tefa's one-press-one-round rule) = that many bones shown.
- Free extra: the same bones on the RIGHT gun folded for empty chambers, so the cylinder shows what is loaded.
- What must change: its row in `vr_gun_table.cpp` is `kNoParts`, and `vr_gun_model.cpp` returns early for that; a row of
  "rounds" (first bone 6, count 6) is needed. The cylinder turns with the gun's animation, so do not add an offset to the
  animated matrix (`dkgm::Move`): write each round's matrix fresh from the item's:
  `M = item, row3 = item.row3 + (P - pivot) * item.3x3`, P = where its back end is to be, in the gun's space.
- Not read: the revolver's own animation set (`Anim\Main\Gun_RevolverV2.xsa`, 13 short sequences in an older layout), so
  whether the game ever hides a round by itself is open.

**Combat shotgun: the separate shell.** Its own model has nothing: bone 2 the ejection cover, 3 the pump, 4 the flap.

**WW1 rifle, Mauser: nothing in the gun.** Rifle: bone 2 is the bolt, all else is one piece. Mauser: 2 the hammer, 3 the
bolt. Stand-in: `Ass_Tactical_Shell` x 5, 0.36 apart, for the rifle; `Ass_Automatic_Shell` x 10 for the Mauser. They are
cases without bullets, and the rifle's would want a size of about 1.4 `[hypothesis: the look]`.

## 3. How a separate model gets into the hand

### The names are already on the list
- `sub_82342F50(map data, name, 1)` turns a model's name into its number: the sister of the sound call from question J
  (`sub_82343BA0`), and **the same list**: both end in `sub_82342C00(map data, "Class:text", kind)`, kinds 3, 4, 5 for
  models, 8 and 9 for sounds. A text already on the list is answered even when the list is closed; a new one gets 0.
  Map data = `*(world + 432)`, as for the sounds.
- `sub_821046F8(map data, number)` gives the model's address and loads it if it is not in memory yet. The held-item set-up
  calls it with the record's number (+42). Nothing has to be freed by us: it stays until the level goes.
- `sub_8230BF50` puts `ShellManager` on every level's list, and its template (`sub_826EE820` / `sub_826EC920`) then asks
  for all eleven case models. The client's copy resolves all of them again (`sub_826EF290`).
- **The name must be exactly the template's**, with its class in front:
  `multitrimesh:models\weapons\Shg_Combat_Shell`. The plain `weapons\Shg_Combat_Shell` is another entry, not on the list.

### What a `multitrimesh:` is, and why it matters
- It is a wrapper (`CXR_Model_MultiTriMesh`, table 0x8208EA40, the real mesh at +24) that draws one mesh many times. Its
  draw (`sub_825DB030`) takes the places from the **draw state**: +64 -> a block with a list of 4x4 places at +36 and how
  many at +60 (u16); state +32 = the first to use, +36 = how many. **State +64 empty = it draws nothing.**
- So writing only the number into a record would show nothing, with no error.
- That block is the very thing a gun's bones use. `sub_8228E4C0(r3, count, 0, 0)` makes one for this picture only (nothing
  to free). r3 = what the drawer's engine object answers at table +164: `sub_821D4BC8` does exactly this for a gun with
  its own r5.
- The game's flying cases are drawn with the same recipe (`sub_826ED438`), so the class is in daily use.
- The places are places in the world, as the bone table's are `[inferred-static: the draw measures the distance to the eye
  from them directly]`.

### Where to put it: the third held record
- Both drawers ask about **three** held records of the drawn player data: A +9760, B +9872 and **C at +10128** (its model
  number at +10170). C's only condition is number != 0: no flags byte, no hide bits. C is copied into the drawn data each
  frame like A and B (`sub_821ADD60`), so it is lent again each frame, and it is out of the way of the one-gun rule, of
  the lent magazine and of a second pistol.
- C is filled by a character event (the same one can fill A or B). If its number is not 0, it is the game's: leave it.
- The port's hook on `sub_821D4BC8` does not know C and passes it straight through (read in `vr_one_gun.cpp`).

The steps, in that hook:
1. At the question about A (where `dklend::AtAsk` runs): if a loose round is in the left hand and C's number is 0, write
   into C: +42 (u16) the case's number, +50 (u8) = 1, +59 (u8) = 23 (attach point and bone, as for B). Leave the rest.
2. Let the game's function run for C. With no skeleton in the model it returns 1 early, does not touch state +64, and never
   reaches `sub_821D3DA0`. The place comes out as the left hand's own attach frame: the attach point belongs to the
   character, so a model without one is fine.
3. If it returned 1 and the record is C and lent by us: make the block for N places, write the N matrices (from the item's
   matrix, the caller's r10 as it was on entry), then on the state (r9 on entry) +64 = the block, +32 = 0, +36 = N.
   No block (0 back) = answer 0, nothing drawn.
- Do not use the left-magazine role for this: that branch hides anything whose bones were not folded.
- Room: both drawers have space for six items and use at most three.
- Keep the number per level (ask again after a level change), and ask by name rather than hard-coding a number.

### And models of our own (DRK-069, DRK-090)
Record C and the many-copies draw are the drawing half, and they work for any model that is on the list. The other half,
getting our own mesh onto it, is not answered here. Two leads, both `[hypothesis]`: our shape written over the points of a
case model once it is loaded, or our own .xmd served when the game asks for that file. A question of its own.

## 4. Place and turn in the palm

- **All seven point the same way: head at -x, front at +x**, long axis x, origin on the axis near the middle. That is the
  guns' own rule (+x = muzzle), so a shell with the gun's own turn already lies right for the loading port, and the
  revolver's rounds point the same way.
- In the left hand's frame +x is where a pistol held there would point and +z is up the handle. The 1911's magazine,
  accepted there since b063, has its middle at about (-0.2, 0, -0.9): use that as the palm.

First guesses, all to be judged on a picture `[hypothesis]`:

| What | Copies | Places (its own origin, in the hand's frame) | Turn |
| --- | --- | --- | --- |
| shotgun shell | 1 | (-0.15, 0, -0.9) | none: front forward |
| revolver rounds | as many as are held | the ring moved as one by (-2.46, 0, -2.48) | none |
| rifle clip stand-in | 5 | x -0.2, z from -1.6 to -0.2 in steps of 0.36 | none: a column along the handle, fronts forward |
| Mauser clip stand-in | 10 | the same, z from -2.5 in steps of 0.36 | none |

- With an open hand this sits at the heel of the hand, as noted for b109's magazines. One shell between thumb and fingers
  needs a spot further along +x and a hand pose; the poses are Tefa's.
- Give it `x / y / z / turn` knobs like `gunmodel.left_*`, one set per kind.

## 5. Live checks, cheapest first

1. **No code:** fire the combat shotgun, one picture with the case in the air. Seen = the many-copies draw works in the
   port. Not seen = stop: section 3 would show nothing either.
2. **Reads only:** ask the names of section 1 (with `multitrimesh:models\weapons\`): each number > 0, each address not 0
   and its first word 0x8208EA40. Player data +10170 stays 0 over a minute of play, a reload and a gun change.
3. **Revolver first** (known way, no new draw): the rounds in the left hand, `gunmodel.left_draws` counting, a picture.
   Then after a shot: the ring must not jump in the hand (the cylinder turned).
4. **Record C with one shell**: count the lends and the blocks made, then a picture. Counting but not seen = the places are
   wrong (print the first matrix beside the left hand's place).
5. **Five in a row**: the same with N = 5.
6. **Putting back:** nothing held = C's number reads 0 in the next frame; a second pistol and a lent magazine still show as
   before (the lines of `dk_reload_all.py` that touch the left hand).
7. A WW1 level for the rifle and the Mauser, last.

## Read against guessed

- Read: the shapes, bones and pack lists; the name and load calls; the wrapper's draw state; the three records; the flying
  cases' draw. My first pass at the revolver's points was wrong (it used each piece's own box; the points are packed
  against the whole model's box); the numbers here are after that was found, and the rounds' middles then match their pivots.
- Guessed: how any of it looks, the places in section 4, the stand-ins' size, the two leads for our own models.
- Not read: the revolver's animation set; what fills record C in normal play.
