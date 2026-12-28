# The sounds of a reload by hand: which, from where, and how to play them (question J, DRK-079)

Static reader, 2026-12-28. Nothing was run. Tags: `[measured]` = read out of the game's own data files,
`[inferred-static 2026-12-28]` = read in the generated code, `[hypothesis]` = my reading of it, to be checked by ear.

Supersedes in part: modding-notes/2026-12-27e, sections 2 to 4 ("The file cannot tell (packed)", "wp_rel_sgcom / sgriot =
the pump", "no name for the pistol's magazine"), and the list of "ready names" in ENGINE-DOSSIER lines 485 to 492.

## Short answer

1. **The files do tell.** Every long gun has a full set of sounds in its own reload, and I matched each one with the
   moment the magazine, pump, drum or bolt moves in the gun's own animation. The pistols, the revolvers and the SMG have
   nothing: their flat reload is only Jackie drawing a gun. One story scene (Sarah, the one-armed reload) does contain
   a real .50 reload with sounds, so there are real pistol sounds to borrow.
2. **Names are only half open.** When a level has finished loading, the game CLOSES the list of names. After that
   `sub_82343BA0` answers only for texts that are already on it, letter for letter with the numbers behind the colon,
   and gives **0** for all others. All sounds of Jackie's own animations are on it. For anything else the game itself
   opens the list for one question and closes it again (one word, +24 of the map data); we can do the same.
3. **Place and loudness:** world vtable +724 = at a place (r4 = the place), +728 = at an object with an offset (stack
   word +84 = the offset). f1 = loudness. r9 = -1 = to everybody, the shooter included. Nothing in this call tells an
   enemy anything.
4. **Yes, from the `sub_8211C540` hook:** the game makes this very pair of calls inside that function, twice.
5. Live checks at the end; the first two are only reads.

## 1. What the game plays, gun by gun

Times are seconds in the animation. "Part" = when the part moves in the gun's own animation file, which has the same
length as Jackie's. Names and times `[measured]`; the last column is the two laid side by side.

### Long guns: everything is there

| Gun | Step | Sound text, exactly as in the file | Time | Part moves |
| --- | --- | --- | --- | --- |
| `ass_automatic` (2.50) | magazine out | `$fol_wea_auto_01:,,64,400` | 0.37 | bone 2 leaves at 0.40 |
| | (fetching the new one) | `$fol_wea_holst_01_02:70,,64,400` | 0.87 | out of sight |
| | magazine in | `$fol_wea_auto_02:,,64,400` | 1.40 | bone 2 arrives 1.47 to 1.57 |
| | magazine seated (click) | `$wp_pickup_tact_01` | 1.53 | rests at 1.70 |
| | cocking handle back / home | **none in the game**, the handle (bone 3) never moves in this reload | | |
| `ass_tactical` (2.50) | hand on the magazine | `$wp_pickup2_sgriot_02:30,,128` | 0.07 | |
| | magazine out | `$wp_pickup2_aut_03:,,128` | 0.40 | bone 2 leaves at 0.43 |
| | (fetching) | `$fol_wea_holst_01_02:70,,64,400` | 0.90 | |
| | magazine in | `$wp_pickup2_tact_01:,,128` | 1.53 | arrives 1.50, rests 1.57 |
| | last tap | `$wp_pickup2_sgriot_03:17,,128` | 1.93 | nothing moves |
| | handle back / home | **none in the game** | | bone 3 never moves |
| `shg_combat` (2.33) | start of the loading | `wp_rel_sgcom_001` | 0.07 | |
| | shells going in (one sound for all) | `wp_rel_sgcom_002` | 0.53 | |
| | **pump back** | `wp_rel_sgcom_003` | 1.57 | bone 3 goes back 1.67 to 1.87 |
| | **pump forward** | `wp_rel_sgcom_004` | 1.90 | bone 3 home 1.97 to 2.00 |
| | **one shell in** | `$fol_wea_sgload_003:50,120,,256` | 0.40 of a 0.53 loop | in Jackie's file (`Rel_SH_multi_loop`), never used by his graph |
| `shg_riot` (3.33) | drum out | `wp_rel_sgriot_001` | 0.30 | bone 2 leaves at 0.37 |
| | (fetching) | `wp_rel_sgriot_002` | 0.87 | out of sight |
| | drum in | `wp_rel_sgriot_003` | 1.47 | arrives 1.50, rests 1.67 |
| | small handle back AND home (one sound) | `wp_rel_sgriot_004` | 2.00 | bone 1 back 1.97 to 2.13, home 2.40 |
| `ww1_rifle_01` (3.07) | bolt open | `wp_riflereload_cock` | 0.07 | turns 0.20 to 0.27, back by 0.43 |
| | clip / rounds out | `wp_riflereload_out` | 0.50 | |
| | handling | `wp_riflereload_move` | 1.40 | |
| | rounds in | `wp_riflereload_in` | 1.70 | |
| | bolt shut | `wp_riflereload_cock` | 2.47 | forward 2.57 to 2.73, turns 2.80 |
| | bolt after each shot (1.67) | `wp_riflereload_cock` | 0.90 | back 1.07 to 1.17, home 1.30 |

- `_001` / `_002` of the shotguns are NOT the pump; only the combat shotgun's `_003` and `_004` are.
- No pump sound after a shot exists in the files read; it may be part of the firing sound `[hypothesis]`.
- `wp_riflereload_*_e` are the enemies' versions: the enemies' own bolt reload uses exactly these `[measured]`.

### Pistols, revolvers, SMG: nothing of their own

Their reload (graph impulse 5, value 2) plays `DPis_Com_Eq_Rgh`, a plain "draw a pistol", at 1.5 times speed: 0.93
`$fol_wea_holst_01_03:25,120`, 1.37 `$fol_wea_handl_03_02:30`, 1.47 `$fol_wea_handl_03_05:70`. The template key
`SOUND_RELOAD` holds names that are in no bank (`wp_reload_pistol`, `$wp_rel_shotgun01`).

The nearest real ones, all `[measured]` names and times:

| Where | What it plays | What the gun does then |
| --- | --- | --- |
| `OneArm_Com_Beh_Pis_Reload` (10.87), the Sarah scene, .50 pistol | 0.37 `$wp_pickup_autopis_01:,,64` | magazine out at 0.57 |
| | 5.13 `$fol_wea_aut_01:,,64`, 5.97 `$fol_wea_aut_06:,,64` | magazine home at 4.87 (just before) |
| | 8.00 `$fol_wea_aut_01:,,64` | slide pulled 7.50 to 8.17, home 8.30 |
| `DPis_Com_Std_Ged_ClipInOut` (6.27), in Jackie's own file | 1.17 `$fol_wea_handl_03_05:28,140`, 1.57 `$fol_wea_handl_03_03:,,64`, 4.87 `$fol_wea_handl_03_03:,,64` | magazine out and in, by the name; no gun track to check against |
| `Pis_Com_Rld` (2.47), the enemies' pistol reload | 1.70 `$fol_wea_handl_03_03:70,,64,256` | |
| `DPis_Com_Std_Ged_Slide` (4.77), Jackie's own file | 0.30 `$fol_wea_handl_05_08`, 0.60 `$fol_wea_handl_03_04:40`, 0.77 `$fol_wea_handl_03_01` | slide play, by the name |

**In no bank at all** (I searched all seven): `fol_wea_handl_05_09` (the ClipInOut gesture asks for it at 4.60),
`fol_wea_aut_03`, `fol_wea_aut_04` (the Sarah scene asks for them), `fol_wea_handl_04_01`, `wp_pickup_owrif`. The game is
silent there. Do not use them.

### What I would play for the hand reload

"On the list" = works with the list closed, because it is in one of Jackie's own sets. "Open" = needs section 2's step.

| Gun | Step | Sound | |
| --- | --- | --- | --- |
| 1911, .50, SO2 | magazine out | `$fol_wea_handl_03_03:,,64` | on the list |
| | magazine in | `$fol_wea_auto_02:,,64,400` (the AK's own magazine in); or `$fol_wea_aut_06:,,64` | on the list; open |
| | slide back | `$fol_wea_handl_03_04:40`, better `$fol_wea_aut_01:,,64` (what the game uses for the .50's slide) | on the list; open |
| | slide home | `$fol_wea_handl_03_01` | on the list |
| Mauser (fixed magazine, bolt on top) | clip in | `wp_riflereload_in` | on the list |
| | bolt back / home | `wp_riflereload_cock` at the back; `$fol_wea_handl_03_01` home | on the list |
| Revolvers | cylinder out / shut | `$fol_wea_handl_04_10:50,250` (his "flip the drum" gesture, 0.30) | on the list |
| | round in | `$fol_wea_sgload_003:50,120,,256` | on the list |
| | alternatives with "rev" in the name | `$fol_wea_rev_01`, `_02`, `_03`, `_05`; in the bank, used by none of the sets I read | open |
| SMG | magazine out / in | `$fol_wea_auto_01:,,64,400` / `$fol_wea_auto_02:,,64,400` | on the list |
| | bolt back / home | `$fol_wea_handl_03_04:40` / `$fol_wea_handl_03_01`; its own `$wp_pickup2_smg_01` is in the bank | on the list; open |
| AK, tactical | handle back / home | `wp_riflereload_cock` (one sound, at the back) | on the list |
| Combat shotgun | shell in, pump back, pump forward | `$fol_wea_sgload_003:50,120,,256`, `wp_rel_sgcom_003`, `wp_rel_sgcom_004` | on the list |
| Riot, WW1 | the table above, step for step | | on the list |

Which of these SOUND right is for ears `[hypothesis]`; the choice by step is from the tables.

### Dry click, draw, put away `[measured]`

- **Dry click:** `wp_dryfire_01` for every gun of the table. The number is already in the weapon object at **+884**;
  `sub_8232D030` plays it at the owner's place. No need to ask for the name.
- Draw a long gun (0.77): 0.20 `$fol_wea_handl_04_09:,,64`, 0.33 `$wp_pickup_tact_01:80,80,64`. Put away (0.67): 0.17
  `$fol_wea_handl_04_14:,,64`, 0.30 `$wp_pickup_sgriot_03:80,80,64`.
- Draw both pistols (0.47): 0.07 `$fol_wea_holst_01_01:40`, 0.20 `$fol_wea_handl_03_01`. Put away (0.60): 0.20
  `$fol_wea_holst_01_02:40`, 0.43 `$fol_wea_handl_03_02:80`.
- Picking a gun up: `wp_pickup_autopis` (1911, .50, SO2, Mauser), `_rev`, `_smg`, `_sgcom`, `_sgriot`, `_aut` (AK, WW1), `_tact`.

### The numbers behind a name `[inferred-static 2026-12-28]`, `sub_823D5DC8`

`$wave;wave2:volume,pitch,near,far,category`. Volume and pitch in per cent (pitch stops at 400), each may be a range
("80-100"); near and far = the distances where it starts to fade and where it ends, in game units; several waves
with `;` between them; an empty field = the default. Without `$` it is a ready-made definition of the bank
(1,586 in `NonStreamed.xwc`; every name offered above was checked against it) `[measured]`. Most single waves have a definition
under their own name too, not all: `wp_dryfire_02` / `_03` exist only as waves, so only with `$`.

## 2. The list of names: open while loading, closed in play `[inferred-static 2026-12-28]`

- `sub_82343BA0(map data, text)` -> `sub_82342C00`: on the list already: its number. Not on it and **bit 0 of map data +24
  is set: 0**. Not on it and the bit clear: the text is added and the new number comes back.
- **Who closes it:** `sub_8247D2E8`, the last step of loading a level, sets +24 to 1. `sub_823EC558` (the player's own
  client taking over the server's list) sets it too.
- **Client and server share one list** in this game (`sub_823EC558` copies the pointer), so a number asked for on the server
  side is good on the client side.
- **What is on it:** `sub_823F6A50` walks ALL events of ALL sequences of each animation set that gets loaded and asks for
  every sound text in it, whether the graph ever plays that sequence or not. So every text of Jackie's files
  (`riflecombatjackie`, `riflecombatjackiecrouch`, `riflecombatjackiegestures2`, `dualpistol`, `dualpistolcombat`,
  `dualpistolcombatcrouch`, `dpis_pistolgrip`) is there wherever his animations are, no matter which gun he owns. That his
  graph loads them all at the start is `[hypothesis]`; check 2 below settles it.
- **Letter for letter:** the whole text is the key, the part behind the colon included (capitals do not matter). With the
  list closed `$fol_wea_auto_01` gives 0 while `$fol_wea_auto_01:,,64,400` gives a number.
- **0** = not on the closed list, or unknown. **0xFFFF / -1** = never an answer of this function. A number above 0 is
  not yet a sound: a `$` text whose wave is in no bank gets a number and stays silent `[hypothesis]`.
- The hiss's 4008 (2026-12-17) came from the heads' own animation set, so it says nothing about new names.

**A text that is not on the list:** do what the game does in the middle of play (`sub_8211A300`, `sub_822B9A70`, `sub_822A6410`,
`sub_822B19C8`, `sub_823E6ED0`, `sub_823E7708`):

```
old = load32(map + 24);  store32(map + 24, old & ~1);
number = sub_82343BA0(map, text);
store32(map + 24, old);
```

Those six do it for registry entries, not for sounds `[inferred-static 2026-12-28]`; that a sound added this way is
loaded in time for its first play is `[hypothesis]`. Numbers belong to one level: ask again after each load, or simply ask
every time as the game does (it is one lookup).

## 3. The play call `[inferred-static 2026-12-28]`

Server world = `*(object + 636)`; its table is `0x82080F80` or `0x82082190` (which of the two the running game uses was not
read; both hold the same two entries). Both entries end in
`sub_82413420`, which writes one message and hands it to each connected client.

| | +724 = `sub_82413260`, at a place | +728 = `sub_824132D0`, at an object |
| --- | --- | --- |
| r3 | world | world |
| r4 | **pointer to the place, 3 floats** | u16 `*(object + 368)` |
| r5 | sound number | sound number |
| r6 | kind: **0 = in the world, at the place** (the game uses 7 for its loops) | same |
| r7 | which variant, 0 | same |
| f1 | **loudness, 0 to 16, 1.0 = as made** | same |
| r9 | which client, -1 = all | same |
| r10 | only used by kinds 2 and 3 (here by value; stack +88 its third float) | pointer, only used by kinds 2 and 3 |
| stack +84 | not used | **pointer to the offset from the object, 3 floats, world axes** |
| stack +92 | 0 | 0 |
| r8 | not read | not read (our code fills it; harmless) |

- **At the hand:** +728 with the player's id and offset = hand place minus `*(player + 128 / 132 / 136)`. The client adds the
  offset to the object's place and keeps the sound on the object, so it moves along when he walks. +724 with the hand's
  world place is simpler and just as good for a short click.
- **Who hears it:** the server sends it to every client, the player's own included; the message can leave one client out
  but these two entries always pass "nobody" there. In single player the own client is called directly, in the same
  tick (`sub_82482148`). So we play it once, and it is heard.
- **The game's own reload sounds go another way:** the player's client plays them from the animation (`sub_821570E8`), for his
  own body as kind 1, not placed in the world. Ours is placed at the hand, which is what we want in the headset.
- **Enemies:** the whole path was read; it builds the message, sends it, and does nothing else when stack +92 is 0. No
  call to anything of the enemies'. So it should alert nobody. Where a shot alerts them was not looked for.
- **Only with a server world.** On a client's world +728 is a message reader (`sub_824A7CE0`) and would go wrong. Guard: compare
  the table address with the two above, or world vtable +44 () = 1.
- World byte +496 not 0 = the server sends no sounds at that moment.

## 4. From the hook on `sub_8211C540`: yes `[inferred-static 2026-12-28]`

The game itself does it there twice: `sub_82343BA0(*(world + 432), "Env_Itm_Mult_Damage_Hit")`, then world vtable +728 with r4 = u16
`*(player + 368)`, r6 = r7 = 0, r9 = -1, f1 = 1.0, two zero vectors, stack +92 = 0. Same object, same thread, same tick. After the
original is fine. Our `vr_heads_react.cpp` already makes the call with the same arguments: it can be lifted into a small shared
function (`PlayAt(object, text, offset, loudness)`), with the open / ask / close step and the table guard added.

## 5. Live checks, cheapest first

1. **Read only, no build:** in play, read `*(world + 432) + 24`. Expected: bit 0 set. If it is clear, the list is open
   and every name works; the open / close step is then not needed.
2. **Numbers only, one build, nothing played:** ask for every text of the "what I would play" table and log the numbers.
   Expected: above 0 for all marked "on the list", 0 for `$fol_wea_auto_01` without its numbers and for `$fol_wea_rev_01`; after
   open / ask / close `$fol_wea_rev_01` above 0 and +24 back to its old value.
3. **Is anything heard at all:** record the PC's sound for a few seconds, play the weapon's own +884 (dry click) once
   through +728, compare with a silent stretch. This also answers the open question of the hiss.
4. The same with `wp_rel_sgcom_003` (on the list) and `$fol_wea_rev_01` (opened). If the first is heard and the second not,
   the late one is not loaded in time: play it a second time before giving up on it.
5. **The place:** +728 with an offset of 200 units to the left, then to the right: the louder channel must change sides.
6. Each table row at its moment in the hand reload. Then Tefa's ears choose between the alternatives.
7. An enemy with his back turned, ten clicks: he must not turn round.
8. A second level, and one where he owns no long gun yet: check 2 again (settles "everywhere").

## Not read

Where a shot tells the enemies; which of the bank's unused names (`fol_wea_sgcomtun_*`, `fol_wea_handl_ha1` / `so1`,
`$wp_dryfire_02` / `_03`) sound like what; whether waves not asked for by the level need time to load.
