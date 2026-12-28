# 2026-12-27e: ports b114 and b115 run: the game-side mirror skip works and gives little; the body waits for 70 degrees (DRK-073, DRK-082)

/lm, Fable, pretend headset, session alone, NY3_Mansion, 15:55 to 16:45. Installed at the end: `build-home-xr-b115`
(exe 7e7c131f7f27, saved `DRK-082/v0.1.0-b087`). The background reader's three reads are at the end, word for word.

## 1. DRK-073: the side views left out on the game's side (`mono.game`) `[verified-live 2026-12-27, simulator, n=1 start each of 2]`

- It works as derived (note 2026-12-27d): with `mono.game 1`, `mono.game_skips` and `mono.game_builds` each count one per
  pair (320 and 318 in 5 s at 64 pairs a second); no crash in 20 minutes over two starts.
- The red/cyan picture of both eyes on the beach in daylight: water, the lighthouse's mirror image, the pier; no missing
  or black water, no ghosting beyond the hands' own depth (`D:/darkness-pics/b115/`, one picture read).
- What it gives, in the dark on the beach, `dk_mono_ab.py --var mono.game` (off = b113's drawing-layer rule):

| run | off (b113's rule) | on (game side) | |
| --- | --- | --- | --- |
| 3 rounds of 8 s, the red/cyan preview still on, the view turned 138 degrees | 48.2 / 45.3 / 47.9 | 35.9 / 50.3 / 50.5 | not clean (round 1 "on" dipped) |
| 4 rounds of 8 s, preview off, view reset | 41.3 / 49.2 / 50.7 / 50.7 | 45.8 / 53.7 / 49.8 / 51.1 | +4 % |
| the same start, `mono.on` 0 against 1 (b113's own gain), 2 rounds of 6 s | 45.1 / 40.3 (nothing) | 48.4 / 48.2 | +13 % |

  So: nothing 43, b113's rule 48, the game side 50 pairs a second. **The game thread's work for the mirror picture was not
  what a pair waits for.** The absolute figures are well under last night's (65 / 72): the PC was busy with other
  sessions' work (43 % of all cores before the game's share was looked at), so only the comparisons inside one run count.
- `dk_threads.py` on b115 with the game side on (400 samples a thread) says where the wait is, as on 2026-12-26:

| thread | share of a core | where |
| --- | --- | --- |
| the drawing layer's (rexgpu-xenos) | 99 % | 46 % its own code, 16 % memory copies, 13 % the graphics driver |
| the port's main thread (plays the packets) | 96 % | 54 % in `sub_8285DEB8` / `sub_8285D568`: the spin wait for the drawing layer |
| the game thread (fills the packets) | 93 % | 30 % in the game's own lock (`sub_820C87F8` / `sub_820C88B0`) |

  The drawing layer's thread is full and the main thread waits for it. The draws b114 leaves out were already left out
  by b113 in that layer, so little was to be had. What cuts the drawing layer's work is stage 2 (one draw stream for
  both eyes: the second eye's 2,810 draws) and whatever makes one draw cheaper there.
- Kept: the switch, **off by default** in the installed b115 (`DK_MONO_GAME=1` before the start script, or `mono.game 1`
  live). On, every side view of every level is shared by both eyes; only the mansion's water was looked at.

## 2. DRK-082: standing still the body waits for 70 degrees; walking it follows `[verified-live 2026-12-27, simulator, n=1]`

`body.dead` 70, `body.walk_dead` 8, `body.walk_lag` 0.08 (all live). Head turned by the pretend headset:

| step | head off the body | the body |
| --- | --- | --- |
| standing, head 60 degrees left, 3 s | 60.0 | stays (`body.turned` 0.0) |
| the left stick pushed (0.5 back) | 60 -> 44 after 0.2 s -> 4 after 0.6 s -> 1.9 | turned 58: there in about half a second |
| stick let go, head 20 further, standing | 22.0 | stays |
| head 80 further, standing | 1.8 | turned all the way (138 in all) |

Not judged: how it feels worn (the snakes swing with the body: is half a second too quick, is 8 degrees too twitchy
while walking); walking straight while looking far to the side now always pulls the body round.

## 3. Tools, and my own slips

- **`dk_try.py` switched VR Bench off whenever any script that imported it ended** (an `atexit` set at import). A helper
  that only borrowed `take_shot()` so took the pretend controllers away from a game kept running: my first body-turn run
  read "walking does nothing" for that reason. Fixed: `dk_try.arm()`, called only by the scripts that switch VR Bench on
  (`dk_try.py`, `dk_place.py`, `dk_controls_test.py`).
- The first start went to the REAL headset: `vrbench.py start` had refused (its output is swallowed by `dk_place.py`) while
  the hold of the game played before was still ending, and the active runtime was Virtual Desktop's. Seen by
  `buttons=0x0000` on every pad line and "doorway: NOT taken". Closed after two minutes. To do: `dk_place.py` should stop
  when `vrbench.py start` fails.
- `take_shot()` gave an all-black window picture twice (F-011 again); the simulator's own capture is the one to use, and
  it shows both eyes only once its red/cyan preview is on (which costs frame rate: switch it off before measuring).

## Not established

A second level; the real headset; `mono.game` over a long session; whether today's low absolute frame rate is only the
busy PC (b113 was not run again today for the same seconds).

---

# The reader's three reads (static, nothing run), as handed in


## 2026-12-27-lm-reader-muzzle-flash.md

## The muzzle flash: what draws it and how to make it smaller (DRK-080)

From: the `/lm` reader, 2026-12-27. Static reading only; nothing was run, no game started. Tags: `[inferred-static]` = read
from the code or the data files, `[measured]` = a number or string read straight out of a file, `[hypothesis]` = a guess.

### Short answer

The flash is **not** one of the `CXR_Model_Muzzle...` classes. Every gun names an **effect** in its template, and the effect
is a list of flat shapes with plain size numbers in the game's own effect file. The smallest sure lever is to multiply those
size numbers when the effect is loaded (one switch, takes hold at the next level load). A live per-draw scale is possible
but is a guess until tried once.

### 1. What the flash is

- Each weapon template in `Content\Registry\Sv.xcr` has `EFFECTLIST` with `EFFECT0 = 1#EffectSystem:FXEffect,<name>`
  `[measured]`. Names per gun: `muzzlefx_gun50cal` (ALL pistols incl. the 1911s, 26 templates), `muzzlefx_Automatic` (the
  rifles, 15), `muzzlefx_ShgCombat` (6), `muzzlefx_ShgRiot`, `muzzlefx_SMG`, `muzzlefx_SO2`, `muzzlefx_Revolver_01/02/03`,
  `muzzlefx_heligun`, `muzzlefx_ancient1/2`. Beside it: `MUZZLE_LIGHT_RANGE` (18 or 24), `MUZZLE_LIGHT_COLOR`
  (120 110 100), `MUZZLEATTACHPOINT` (the light on the world, a separate thing from the flash picture).
- `EffectSystem` = the model class `CXR_Model_EffectSystem` (function table `0x82087858`, made by `sub_824E1128`, 544 bytes).
  `FXEffect` = the file `Content\Registry\FXEffect.xcr`; the name picks one entry in it `[inferred-static]`.
- The entry is a list of layers `[measured]`, sizes in game units (39.37 units = 1 m, so 1 unit = 1 inch). The pistol
  (`MUZZLEFX_GUN50CAL`): 3 CONE (outer radius 5 / 5 / 3.5, height 3 / 3 / 6, lit 0.1 s), 2 BEAM (width 2, length 30,
  0.2 s), 1 BEAMSTRIP (smoke trail, width 3, 0.8 s, history 1 s), 1 PARTICLESOPT (sparks), 1 QUAD **smoke puff, width 10,
  stays 2 s, history 3 s**. Rifle (`MUZZLEFX_AUTOMATIC`): cones radius 5 / 4 / 2, 3 beams **length 70** width 4, two spark
  layers, a **heat-haze QUAD width 7 for 2 s** and a smoke QUAD width 10 for 2 s. Shotguns: cone radius 6, smoke QUADs
  **width 22 and 20**, a flat QUAD 18 (combat) / 12 (riot).
- So what blocks the view is likely two things: the 25 cm wide star for 0.1 s, and the smoke / haze squares that stay
  for 2 seconds right at the muzzle `[hypothesis: which of the two Tefa means]`.

### 2. The code

- `sub_822BF848` (the item's key reader; `EFFECTLIST` = hash 0xA7C1B409): for each `EFFECT<n>` child it splits the text at
  `#`, stores the number in front (1 for the muzzle effect; the Darkness guns also use 2 and 4) and the model's resource
  number from `sub_82342F50(map data, name, 1)`. They land in the array at **item + 504**: u16 model number at
  `[item+504] + 4 + 4n`, u16 the number before `#` at `+ 6 + 4n`; a u16 per effect at `[item+520] + (n+2)*2` is zeroed
  `[inferred-static]`.
- `sub_8232BD90(item, owner number)` is the "flash now" call (called from the shot `sub_8232D030` and three others). If
  **flags2 bit 5 (`nomuzzle`, item + 584 & 0x20)** is set it does nothing. Else it sends message **4266** to the owner
  object twice (world vtable + 660), and writes item + 828 = tick + 10 `[inferred-static]`. Who receives 4266 and how
  the effect is then put on screen was not followed (not found in the time).
- Loading the effect: `sub_824DA228(model, "FXEffect,<name>")` (the model's create, vtable + 24) opens the registry and
  calls `sub_824D8BA8(model, effect node)`. That one, per layer: clears a work record on its stack (`sub_824CD2C8`), reads
  every key into it with `sub_824DD3D8(model, key node, record)`, then hands the record to one of five makers, one per
  layer kind: `sub_824CFFB0` (BEAM, into model + 60), `sub_824D2828` (+ 68), `sub_824D51F0` (+ 124), `sub_824D6A10`
  (+ 92), `sub_824D6748` (+ 100); r4 = the record in all five `[inferred-static]`; which maker is which kind beyond BEAM
  was not mapped.
- Where the sizes sit in that work record `[inferred-static, from sub_824DD3D8]`: LENGTH + 24, WIDTH + 28, WIDTH2 + 32,
  HEIGHT + 36, STRIPHEIGHT + 56, WIDTHNOISE + 60, INNERRADIUS + 64, OUTERRADIUS + 68, SPHERERADIUS + 72. Each is a pointer
  P (0 when the key is absent); the count is the u32 at P, the floats start at P + 4 (read in full for WIDTH; the others
  follow the same code shape, not each read to the end). Particle sizes (`SZ0..SZ3` inside `OP_STRING`) go another way,
  not read.

### 3. What I would hook

**A. Size at load (sure, small).** `[inferred-static]`
1. `REX_HOOK_RAW(sub_824DA228)`: r4 is a plain text pointer; if it contains `muzzlefx` (case-blind) set "a muzzle effect
   is loading", call the original, clear it.
2. `REX_HOOK_RAW` on the five makers: while the flag is set, multiply every float of the arrays at record + 24, 28, 32,
   36, 56, 64, 68, 72 by the setting (0.4), then call the original.
Cost: the setting is read when the level loads its effects, so a change shows after the next load, not at once. It does
not shrink the spark particles. It also shrinks the enemies' flashes (same effect entries), which is harmless.

**B. Size live, per draw (a guess, needs one try).** `[hypothesis]` Our hook on the engine's "draw this model"
(`sub_825E45B8` in `vr_heads.cpp`: r4 = model, r5 = world matrix) could scale the three axis rows of the matrix when the
model's function table is `0x82087858` and the model is one remembered from step A.1. Not known: whether effect models
go through that call at all, and whether the camera-facing squares (the smoke) take their size from the matrix. First a
log line in that hook during a shot.

**C. Less smoke rather than smaller.** `[hypothesis]` In A.2 the QUAD layers with `Billboard` could get a smaller
factor of their own (or their DURATION cut), since they are what lingers.

**D. Off entirely.** `[inferred-static]` Set bit 0x20 at item + 584 on the held gun, or return early from `sub_8232BD90`:
no flash at all. A switch, not a size.

### 4. The three names asked about

- `nomuzzle` `[measured: table 0x82A3FD48, entry 5]`: item flag, `FLAGS2` bit 5 (item + 584 & 0x20). Tested in
  `sub_8232BD90` only (scan of every read of + 584): no flash message is sent `[inferred-static]`.
- `nomuzzleflash` `[measured]`: bit 1 of the flag table at `0x82A48BD8` (flashlight, nomuzzleflash, mountlight,
  waitspawn, blackholeenabled ...), read by `sub_826D3960` into the u16 at object + 602. The strings sit with
  `CWObject_Turret`: it is the mounted guns' flag, not the hand guns' `[inferred-static]`.
- `muzzlevisibility` `[measured]`: entry 18 of the character flag table at `0x82A47310` (stunnable, waitspawn ...
  nogunkata, muzzlevisibility, usednaweapons ...), read by `sub_82146F28` / `sub_8214C5B8`. Meaning not read; by its
  neighbours a character setting (a shot's flash making the shooter visible to the AI) `[hypothesis]`.
- `MUZZLEFLASH` (0x8206B8A4) belongs to the rail turret (`sub_822D2638`, beside LASERBEAM, PROJECTILE, SOUND_FIRE), not
  to hand guns `[inferred-static]`.
- `CXR_Model_MuzzleShotgun / AttackDroid / RiotSingle / Riot / Flame`: registered classes (factories `sub_824C7BD8`,
  `sub_824C7B28`, `sub_824C7A78`, `sub_824C79C8`, `sub_824C7918`; each 144 bytes with one float 16.0 at + 36), but **no
  weapon template names them** `[measured: Sv.xcr searched]`: leftovers from the older game, not our flash.

### 5. How this was read

`dev-archive/tools/registry/xcrdec.py` decodes both `Sv.xcr` and `FXEffect.xcr` (same file kind); the copies read are the
ones in the build folder on D:. Nothing of the game was copied or committed.

## 2026-12-27-lm-reader-reload-sounds.md

## Reload, rack and magazine sounds: how the game plays them and how we can (DRK-079)

From: the `/lm` reader, 2026-12-27. Static reading only; nothing was run. Tags: `[inferred-static]` read from code or data,
`[measured]` a string or number read straight from a file, `[hypothesis]` a guess, `[verified-live ...]` quoted from an
older note of ours.

### Short answer

- The call to play one of the game's sounds by its name is already in our code and already ran without a crash
  (`vr_heads_react.cpp`, the heads' hiss): **`sub_82343BA0(map data, name)` gives a number, world vtable + 728 plays it at
  an object.** The reload work can reuse it as it is.
- The guns' template key `SOUND_RELOAD` is **dead**: the names it holds are in no sound file. The reload sounds of the
  flat game come from the **reload animation's own sound events**, and our hand reload never plays that animation; that
  is why the hand reload is silent.
- The game ships a ready set of small weapon sounds (magazine out, magazine in, cock, shell in, handling clicks, holster,
  drop); their names are listed in section 3.

### 1. How the flat game does it

- The weapon's key reader `sub_8232B898` takes `SOUND_RELOAD` (hash 0xFB55AFDF) into **item + 880** and
  `SOUND_OUTOFAMMO` into **item + 884**, as sound numbers `[inferred-static]`. The game's reload `sub_8232C140(item,
  owner)` plays + 880 at the owner (world vtable + 728) and then starts **item animation 36** (`sub_822C26C8(item, owner,
  36)`); the dry click plays + 884 at a position (world vtable + 724) in `sub_8232D030` `[inferred-static]`.
- What the templates hold `[measured, Sv.xcr]`: pistols, SMG, revolvers `SOUND_RELOAD = wp_reload_pistol`; shotguns
  `$wp_rel_shotgun01`; **all rifles: empty**. `SOUND_OUTOFAMMO = wp_dryfire_01` (the ancient guns `wp_dryfire_ancient_01`).
  `SOUND_PICKUP = wp_pickup_autopis / _aut / _sgcom / _sgriot / _rev / _smg / _tact / _owrif`.
- **`wp_reload_pistol` and `wp_rel_shotgun01` are in no file but the templates** `[measured: every file under Content,
  Content_Eng and System searched]`. The sound bank `Content\Waves_Xenon\NonStreamed.xwc` has neither. So + 880 gets no
  playable sound and the game's reload noise cannot come from this key `[inferred-static]`. (`wp_dryfire_01` and the
  pickup names ARE in the bank: those two keys are live.)
- Sound events in animations are text of the form **`$<sound name>:<volume>,,<number>`** (seen in clear in
  `Content\Anim\All.xac`: `$fol_wea_handl_05_09:95,,128`, `$fol_wea_holst_01_03:70,,128`) `[measured]`. Most of that file
  is packed, so the events of the reload animations (`anim\weapons\*.xsa`, sets `AnimSet_GunReload`,
  `AnimSet_AssaultReload`, `AnimSet_ShotGunReload`) could not be read from the outside. That the reload sounds are such
  events is `[hypothesis]`, but a strong one: the bank holds the reload sounds, no template names them, and the rifles
  have no `SOUND_RELOAD` at all yet do make noise in the flat game.
- **Our hand reload** writes the round count itself (item + 396 in `vr_hand_reload.cpp`) and never calls
  `sub_8232C140`, so animation 36 and its sound events never run `[inferred-static]`.
  *(Corrected 2026-12-28, the reader: the 36 of `sub_822C26C8(item, owner, 36)` is a WAIT in ticks (item+556 = now + 36), no animation number.)*

### 2. The call our code can make

All from `engine-research/2026-12-17-reader-heads-colour-hiss-recipes.md` (B3) and `vr_heads_react.cpp`, where it is
written out in full:

- Name to number: `sub_82343BA0(r3 = map data = *(world + 432), r4 = guest pointer to the zero-ended name)`, number back
  in r3. New today `[inferred-static]`: a name that starts with **`$`** is looked up as a bare wave (resource kind 9),
  any other name as a sound definition (kind 8). The bank has both lists: e.g. the definition `wp_riflereload_cock` and
  the waves `wp_riflereload_cock_01..04`. Use the plain names without `$` first.
- Play at an object: world vtable + 728: `r3 = world, r4 = u16 *(object + 368), r5 = number, r6 = 0, r7 = 0,
  r8 = &zero vec3, r9 = -1, r10 = &second zero vec3, f1 = 1.0 (volume), stack r1+84 = &zero vec3, r1+92 = 0`.
- Play at a position: world vtable + 724, as `sub_8232D030` calls it: `r3 = world, r4 = &position (3 floats), r5 = number,
  r6 = 0, r7 = 0, r9 = -1, f1 = 1.0`, and a zero vec3 handed over through r10 / the stack. Read from one call site only;
  the + 728 form is the proven one. For a gun in the hand, playing at the player object is enough.
- State of proof: `[verified-live 2026-12-17, simulator]` a name asked for in mid-game gave a number (4008) every time
  and the play call returned without a crash, 10 times. **Nobody has listened yet**: whether it is heard is still open,
  and it is the first thing to check (one shot with `wp_dryfire_01`, a sound known to be loaded).
- Game thread only (call from a hook that runs on it, as the heads code does). `[hypothesis]`: a sound not preloaded by
  the level may give a number but play nothing; the weapon sounds below sit in the always-loaded bank, so they should.

### 3. The names to use `[measured: NonStreamed.xwc name tables]`

- Rifle magazine: `wp_riflereload_out`, `wp_riflereload_in`, `wp_riflereload_cock` (4 takes), `wp_riflereload_move`
  (each also with `_e` = the enemy's, quieter or farther, version `[hypothesis]`).
- Shotgun: `fol_wea_sgload_001..003` (a shell pushed in), `wp_rel_sgcom_001..004` and `wp_rel_sgriot_001..004` (the pump
  of each shotgun), `fol_wea_sgcom_02`, `fol_wea_sgcomtun_01/03/04/05`.
- Pistols: `fol_wea_aut_01/02/05/06` and `fol_wea_auto_01..03` (automatic pistol: slide and magazine; which take is
  which is not known without listening), revolver `fol_wea_rev_01/02/03/05`.
- Handling clicks: `fol_wea_handl_01_02 ... 05_10` (about 25), `fol_wea_handl_ha1`, `fol_wea_handl_so1`; holster
  `fol_wea_holst_01_01..03`; drop `fol_wea_drop_01/02`; dry click `wp_dryfire_01..03`; pickup `wp_pickup_*`; shells
  on the floor `wp_9mm_bnce`, `wp_762_bnce`, `wp_sgshell_bnce`.
- No name with "mag" or "clip" exists; the pistol's magazine sounds are among the `fol_wea_aut*` takes.

### 4. How to learn which sound each gun's flat reload really uses

The file cannot tell (packed). Cheapest live route `[hypothesis]`: a log line in a hook on `sub_82343BA0` (name in r4)
catches every name the game asks for; if the reload events ask at load time, add a log on the play side too (the function
behind world vtable + 728, read once from the live table) and do one flat reload per gun kind. Then our hand reload
plays the same names at the matching hand moments: magazine out, magazine in, rack / pump, shell in.

### 5. Our own made sounds

Not read today. The game's bank is a game file (not to be shipped changed), so a sound of our own would be played by our
side of the port rather than added to the bank `[hypothesis]`; where the port mixes sound was not looked at.

Read with `dev-archive/tools/registry/xcrdec.py` on the D: build copy of the data; nothing of the game copied or
committed.

## 2026-12-27-lm-reader-fire-rate.md

## Fire rate: where it lives, what clock gates a held trigger, and whether two eye frames can speed it up (DRK-081)

From: the `/lm` reader, 2026-12-27. Static reading only; nothing was run. `[measured]` = read straight from a file,
`[inferred-static]` = read from the code, `[hypothesis]` = a guess.

### Short answer

- The rate is the template key **`RELOADTIME`** (seconds between shots), turned once into whole game ticks at
  **item + 308**. After each shot the item's "ready again" tick at **item + 556** is set, and a held trigger fires again
  only when that tick has passed. **The clock is the game's whole-number tick**, not seconds and not drawn frames.
- **The suspicion (once per drawn frame, so twice per pair) is not supported by the code read**: a second run inside the
  same tick cannot fire, because the gate compares tick numbers. What the code cannot tell is whether our build's
  ticks themselves come at the flat game's pace; one log line settles that (section 4).
- By the numbers the rifles are simply fast in the game as shipped: the AK fires 10 a second and empties its 20 rounds
  in 2.0 seconds at 30 ticks a second. "Depletes too quickly" may be the game's own rate, felt more with a hand reload.

### 1. The key and its values `[measured, Sv.xcr]`

`RELOADTIME` (hash 0xED588766), read in the item's key reader `sub_822BF848`: **item + 308 = whole part of
(RELOADTIME x world + 416)**, world + 416 = ticks a second `[inferred-static]`; the text "anim" instead of a number
gives -1. There is no other rate key on the guns (searched every key with TIME, RATE, DELAY, FIRE, BURST, AUTO).
Automatic or not is the `singleshot` flag in `FLAGS`.

| Gun | RELOADTIME | Magazine | item + 308 at 30 ticks/s | Real gap (ticks) | Shots a second | Magazine lasts |
| --- | --- | --- | --- | --- | --- | --- |
| WEAPON_AUTOMATIC (AK) | 0.08 | 20 | 2 | 3 | 10 | 2.0 s |
| WEAPON_AUTOMATIC_1 | 0.08 | 65 | 2 | 3 | 10 | 6.5 s |
| WEAPON_TACTICAL (M4) | 0.10 | 25 | 3 | 4 | 7.5 | 3.3 s |
| WEAPON_SMG, _SILENCED | 0.05 | 30 | 1 | 2 | 15 | 2.0 s |
| Pistols (1911s, .50, SO2, revolvers), singleshot | 0.15 | 7 / 8 / 12 / 6 | 4 | 5 | 6 at most | n/a |
| WEAPON_SHGRIOT (automatic shotgun) | 0.16 | 64 | 4 | 5 | 6 | |
| WEAPON_SHGCOMBAT, singleshot | 0.5 | 12 | 15 | 16 | 1.9 at most | |

The last three columns are worked out, not read: they assume 30 ticks a second (dossier, `[inferred-static
2026-09-18]`) and the "+ 1" of section 2. Where world + 416 is written was not found.

### 2. The gate `[inferred-static]`

- **Setting the wait:** the shot's count `sub_82325CA8` (our hand-reload hook sits on it and does not touch this part)
  calls, when r8 (play the fire animation) is set and item + 308 > 0, `sub_822C26C8(item, owner, r5 = item + 308)`.
  That reads "now" with `sub_822C3C28` (message 4097 to the owner; if that gives 0, the world's tick `world + 408`) and
  writes **item + 556 = now + item + 308**; if item + 556 is still ahead of now, it adds the interval on top instead.
  (r5 = -1 means "wait 10000 ticks", 0 clears, below -1 sets the past.)
- **Asking "may it fire":** in the character's trigger handler `sub_8211C540` (slot 0 at 0x8211D3xx, the second gun
  further down, same shape): after the item says yes to its own checks (vtable + 236), it fires only when
  **item + 556 < the tick at client data + 32** and `sub_821BA620(cd + 4384, 1)` agrees. Strictly below, so a gun that
  fired on tick T with interval I fires next on tick **T + I + 1**.
- The dry click in `sub_8232D030` uses the same pair (item + 556 against `sub_822C3C28`).
- So both sides are whole ticks. No float seconds, no frame counter, no real-time clock anywhere on this path.

### 3. Does drawing two eye frames per moment speed it up?

- `DK_EYES_ONE_STEP=1` runs only the game thread's DRAW function (`sub_820E2058`) a second time and replays clock reads
  inside that second run. `sub_8211C540`, `sub_82325CA8` and `sub_822C26C8` are simulation code; nothing read puts them
  under the draw function `[inferred-static: callers of sub_8211C540 are sub_82116B10 and sub_82117FB0; their own
  callers are through function tables, not followed]`.
- Even if the trigger handler did run twice in one tick, the second run finds item + 556 = T + I, not below T, and
  does not fire. **Ruled out for "twice per tick".**
- **Cannot tell from the code:** (a) whether in our build the tick (`world + 408`, cd + 32) advances 30 times a real
  second; if the step ran faster, everything would be faster, not only guns; (b) whether the two "now" values (the
  4097 answer used to set the wait, cd + 32 used to test it) are the same number in our build; if one ran ahead, the
  gap would shrink.

### 4. The one measurement that settles it

In the existing hook on `sub_82325CA8`, for the player's gun, one log line per shot while the trigger is held on the AK:
**real time in ms, `world + 408`, client data + 32, item + 308, item + 556 (before the original)**. Twenty shots.
- Tick gap 3 and about 100 ms between shots: the build is exact, the rate is the game's own; change it as in section 5.
- Tick gap 3 but well under 100 ms: the ticks come too fast in our build (a stepping fault, look at the loop).
- Tick gap 1 or 2, or item + 308 not 2: the wait is not being set or tested as read (then look at the two clocks).

### 5. To change the rate `[inferred-static]`

Write **item + 308** on the held gun (whole ticks; AK 2 now; 4 gives 6 a second, 5 gives 5 a second), once when the
gun comes to hand, from a live setting per gun kind. The steps are 33 ms wide, so the choices are 30 / (n + 1) shots a
second: 15, 10, 7.5, 6, 5, 4.3. The enemies' guns are separate items and keep theirs. Not checked: whether item + 308
is saved with the game (then a changed value would stay in a save) and whether the fire animation or sound loop of
the rifles needs the old pace (item + 660 / + 664 go to the owner with messages 4125 / 4124 from the same call).
