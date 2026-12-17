# DRK-044 / DRK-045: hook recipes for the heads' colour, hiss and look (2026-12-17, the reader, static)

Verifies and corrects `2026-12-02-mod-heads-hiss-colour-anger.md`. **The game was not launched; nothing here has run.**
Read from the generated code (`fn.py`), the unpacked image (`img.py`, `vt.py`) and two data files pulled from
`NY1_Butcher_Common.XDF` / `NY1_Cemetery_Common.XDF` with `staging/.../hand-skel-2026-11-15/arena.py`
(`anim\animgraphs\ag2demonheads.xah`, `anim\demonhead\demonhead.xsa`). Tags: `[measured]` = read in code or data,
`[inferred-static]` = follows from what was read, `[hypothesis]` = a guess. All guest memory is big-endian; floats are
IEEE f32 big-endian (use the `GuestFloat` / `StoreGuestFloat` helpers of `vr_heads.cpp`).

## Corrections to the 2026-12-02 note (read these first)

1. **The heads are tentacle slots 1 and 2, not 0 and 1** `[measured]`. clientdata holds 5 slots: a 640-byte block per
   slot at `cd + 496 + 640*k` and a 464-byte block per slot at `cd + 3728 + 464*k` (k = 0..4; counts at `cd + 3696`
   and `cd + 6048`). The token byte is at 640-block + 513: k=1 -> `cd + 1649`, k=2 -> `cd + 2289`, k=4 -> `cd + 3569`
   (the old note's three addresses; they are slots 1, 2, 4).
2. **Impulses 20 / 22 / 25 are not "growls"; they are the three `hrt ...` animations, and the game plays them on an
   idle timer, not on damage** `[measured in the graph data and code; that "hrt" means "hurt" is a hypothesis]`.
3. **state + 28's top byte is the mesh VARIATION index** (which surface set of the model is drawn), not "the surface".
4. **state + 32 is "user colour 0"** of the surface renderer: an ARGB every surface layer's colour is multiplied by.
   The game itself writes unequal channels (up to pure red) into it for the heads' own draw.
5. The sound name table has 13 names only, none a hiss (list below).

---

## A. COLOUR (DRK-044)

### A0. The 88-byte animation state (the engine's draw argument r6) `[measured: sub_8212EC20, sub_82170308]`

| offset | type | what |
| --- | --- | --- |
| +0, +8 | f64, f64 | animation times (surfaces animate on +0) |
| +16, +18 | u16, u16 | |
| +20, +24 | f32, f32 | |
| +28 | u8 | **variation index** (mesh draw `sub_825C4C50`: `lbz 28(state)`, used as index into the model's variation table `*(model+36)`, 0 if out of range) |
| +29 | 4 x 2-bit fields | (bits 8..15 of the u32 at +28) flags for the four attached models at +68..+80 |
| +30 | u16 | |
| **+32** | **u32 ARGB** | **user colour 0** |
| +36 | u32 ARGB | user colour 1 |
| +40, +44 | u32, u32 | |
| +48..+58 | u16 x 6 | |
| +60 | u32 | |
| +64 | u32 | skeleton instance (instance + 36 bone table, + 60 u16 bone count: 48 hugin, 47 munin) |
| +68..+80 | u32 x 4 | attached models |
| +84 | u32 | |

### A1. What state + 32 does `[measured]` -> the best colour route

- The mesh draw's surface step `sub_825BBE40` builds a small parameter block: `param+16 = state+32`,
  `param+20 = state+36` (both default 0xFFFFFFFF), and calls the surface renderer `sub_82298340` once per surface
  (flags 128; **4224 when the alpha byte of state+32 is below 255**, i.e. the draw is then treated as see-through).
- In `sub_82298340` (at `0x82299600`): for each surface layer, the 4 bytes at `param + 16 + 4*(layer[16] & 1)` are
  turned into four floats, reordered A,R,G,B -> R,G,B,A, and **multiplied into the layer's colour**. With no param
  block the value is 0xFFFFFFFF (no change). Layers with flag 0x01000000 and `layer[16] > 15` take an engine colour
  instead.
- **The game uses it on the heads' own draw**: in the tentacle draw `sub_827357E0` the head's state + 32 comes from
  its stack slot r1+328 = 0xFFFFFFFF, or, when a Darkness power is selected, the result of `sub_8272A140`: white
  blended by the four power intensities (`cd + 424..436`) towards (A,R,G,B) = (255,183,181,106), **(255,255,0,0)**,
  (255,164,225,159), (255,159,202,225). So a full red tint of the head's draw is something the shipped game does.
- **So: writing `state + 32 = 0xFFFF4040` at our `sub_825E45B8` hook is the game's own mechanism**
  `[inferred-static]`. What is NOT known: how much of the head's look goes through these multiplied layers (if the
  body is lit by the light passes and only the glow/eye layers go through `sub_82298340`, only those tint)
  `[hypothesis either way; one run settles it]`.

**Recipe A-1 (best, 5 lines in the existing hook):** in `REX_HOOK_RAW(sub_825E45B8)`, when `tl_depth > 0` and
`HeadOfCount(...) == touched head`: save `old = REX_LOAD_U32(state + 32)`, `REX_STORE_U32(state + 32, 0xFFrrggbb)`,
call the original, restore `old` (the state is the tentacle draw's stack block r1+448, reused for the glow layers and
for the parts hung on the head; restoring keeps them as they were, or leave it to tint those too). **Keep alpha 0xFF**
(below 255 changes the draw's flags). It is a multiply: it can only take colour away (0xFFFF4040 = keep red, cut green
and blue to a quarter). Draw thread; the write goes to a stack copy; the queue copies the state by value
(`sub_821386E8` -> `sub_8212EC20`) during the call, so restoring afterwards is safe.

### A2. sub_82739CE0, the glow layers `[measured]` -> the fallback route

Entry registers:

| reg | what |
| --- | --- |
| r3 | clientdata (the tentacle draw's own r3) |
| r4 | parameter block on the tentacle draw's stack (its r1+1504), **built once per frame and shared by both heads' calls** |
| r5 | the engine (its vtable + 100 = `sub_825E45B8`) |
| r6 | the head's model |
| r7 | world matrix (caller's r1+544) |
| r8 | the head's state (caller's r1+448) -> `+64` instance -> u16 `+60`: **48 = hugin, 47 = munin** |
| r9 | draw flags (the function ORs in 32) |

The parameter block (r4):

| offset | type | what |
| --- | --- | --- |
| +0..+12 | f32 x 4 | the four layer intensities. Start as `cd + 424..436`, then per frame: the selected power's goes `clamp01(v + step)`, the others `clamp01(v - step)`, **then squared** (step = frame time x tick rate x 4.25). So yes a stack copy, but an eased one. |
| +16 | f32 | `cd + 448` |
| +20, +24 | f32, f32 | two counts (as floats) |
| +28 | f32 | 0 or 1 |
| +32 | f32 | `world + 412` |
| +36 | f32 | a value from the world's vtable + 228 |
| +40 | u32 ARGB | colour of layer 5; 0xFFFFFFFF or `sub_8272A3D8`'s blend towards (255,243,120,37), (255,255,26,26), (255,47,233,27), (255,34,62,255) |
| +44 | u8 | picks state + 48 = 1 (set) or 253 (clear) |

What it does: copies the state to its own stack (r1+96), then for i = 1..4: skipped when `|v_i| < 0.001`; else
`g = clamp(int(v_i * 255), 0, 255)`, **state + 32 = 0xFF000000 | g<<16 | g<<8 | g**, state + 28 top byte = i
(variation i = `PowerTatto<i>`), state + 0 = a 0..1 blend value, and the engine's draw (vtable + 100, r7 = 0, flags
| 32). Then layer 5 always: variation 5 (`LevelTatto`), state + 32 = `r4 + 40`, state + 0 = `(p24 - 20) * 0.05 - p28`.
So: **intensity range 0..1, clamped to 0..255 on the way to a grey multiplier; the hue comes from the surface, and the
multiplier may have unequal channels** (the game does that itself for layer 5, with saturated red / green / blue).

**Recipe A-2 (fallback, or on top of A-1): light and colour one head's tattoos.**
- Hook `sub_82739CE0` at entry: head = bone count via r8. For the touched head, save the four floats at r4+0..12, store
  e.g. 1.0 into the wanted one(s), call the original, **restore the floats** (the block is shared with the other head's
  call in the same frame).
- The layers then pass through our `sub_825E45B8` hook with `state byte +28` = 1..5 and state + 32 = 0xFFgggggg: there
  replace state + 32 with the wanted ARGB scaled by g (the state is `sub_82739CE0`'s own stack copy; no restore needed).
  Red on a layer only shows if the layer's texture has red in it `[hypothesis: the tattoo textures are light enough]`.

### A3. Not done

A per-draw material colour among the shader constants written in `sub_82248C80` was **not looked for** (out of time).
Only needed if a run shows A-1 and A-2 both invisible.

**Ranking: 1) A-1 (state + 32 on the head's own draw). 2) A-2 (force a glow layer on for that head and colour it).**

---

## B. HISS / HURT REACTION (DRK-045)

### B1. The functions `[measured]`

**`sub_82728850(r3 holder, r4 ctx, r5 token, r6 value)`**: sends impulse (type 3, value) to graph token r5:
`sub_8242BD30(*(holder+272), ctx, &{u16 3, u16 value}, token, 0)`; ORs the result (u8) into the byte `holder + 320`
(= `cd + 400`, the "send to clients" flag the refresh reads); returns that result in r3.

**`sub_82728B20(r3 holder, r4 ctx, r5 token (signed byte), r6 on (u8))`**:
- refuses (r3 = 0, nothing sent) while `u32 holder[4*(75 + token)] & 0x101` is set.
- on != 0: random 0..2 from the game's random object (`*(*(0x82A690F8) + 88)`, seeded with the tick `world + 408`),
  never the same twice running for token 0 (memory at 0x82A48E00) and token 1 (0x82A48E04); 0 -> impulse **20**,
  1 -> **22**, 2 -> **25**. Sends it with `sub_82728850`. Then sets the head's end-tick
  `holder[4*(70 + token)] = tick + 1 + int(tickrate(world+416) * length)` (length = float + 68 of the token's current
  animation). For 25 it also plays `SOUND_WHISPER` (u16 at `cd + 482`) through world vtable + 728 and sets the end-tick
  to `tick + 3.27 s`. Returns `sub_82728850`'s result.
- on == 0: clears the end-tick, sends impulse **21**.

**What the impulses are, from `ag2demonheads.xah` + `demonhead.xsa`** `[measured: the tables; inferred: my reading of
the table fields, which is consistent on both heads for 20/22/25]`. The graph has two mirror blocks: block 1 is
started by token 0 and plays the hugin / "rgh" animations, block 2 by token 1 and plays munin / "lft".

| impulse (3, v) | token 0 (hugin) | token 1 (munin) |
| --- | --- | --- |
| 20 | `hrt rgh - rgh` | `hrt lft - lft` |
| 22 | `hrt rgh - frnt` | `hrt lft - frnt` |
| 25 | `hrt rgh - frnt up` | `hrt lft - frnt up` |
| 21 | back to the base state (no animation of its own) | same |
| 24 | (unclear) | `talk to player - lft` |
| 17 | `Growl_3D_Pose_Rgh` (unsure) | `mh talk to  pl - lft` (hold) |
| 18 | `IntoGrowl_Rgh` (unsure) | `talk to pl back - lft` |
| 23 | (unclear) | `sleep_lft` |
| 10..13 | `dev4_hugin`, `devour var5_hugin`, `hugin_dev_dark`, `dev_var3_hugin` | devour set |

Other values the graph answers to: type 3: 10-18, 20-25, 29, 100-104, 106, 107; types 5-13 with value 0 / 1; type 4
value 0 / 1; type 6 values 201-207. **The exported name lists (impulse names, state names) are not in the shipped
archives** (only the first 16,265 of the file's 27,299 bytes are packed), so no impulse is *named* hiss or pain.
`demonhead.xsa` does carry sound keys `gam_drk_dhead_pain_01l/01r`, `hiss_01l/01r/02l`, `shorthiss_01l`,
`hissnap_01l/01r`, `snarl_01l/01r`, `growl1_01l/01r`, `growl2_01l/02l/01r`, `growlsh_01l/01r`; **which sequence owns
which key was not worked out** `[open]`. The `hrt` animations are the natural owners of the pain sounds `[hypothesis]`.

**How the game itself uses it** `[measured: sub_8272AE58, sub_82729330]`: each slot's 464-byte block has a state byte
at +0. In state **4**, when the idle counter `cd + 420` (s32, counts up every tick) reaches the random limit
`cd + 416` (s32), the game calls `sub_82728B20(on = 1)`, sets the state byte to **7** and ORs 2 into `cd + 12`. In
state **7**, when the end-tick has passed, it calls `sub_82728B20(on = 0)`, sets the state byte back to 4 and ORs 2
into `cd + 12`. So this is the heads' periodic idle flinch, and **the game ends it by itself only when the state byte
is 7**.

### B2. Where to call it `[measured unless tagged]`

`sub_82716A58` is slot + 92 of the Darkness object's class table at `0x820952B8` (+84 is the OnMessage
`sub_82715900`), and its address also sits in a table of (code, function) pairs at `0x820B4144` whose meaning was not read. r3 = the object. It runs the clientdata
update `sub_82729330(cd)` (which holds every per-tick counter of the heads and is the only caller chain of the game's
own `sub_82728B20` idle call), then the graph refresh, then copies `cd + 400` into the object's dirty bits
(`object + 632`). `[inferred-static]`: it is the server-side per-tick refresh, game thread; it was not seen running.

Chain from r3 (object):
- `cd = u32 *(object + 396)`; `world = u32 *(object + 636)` (also `cd + 32`; `cd + 28` = the object)
- `holder = cd + 80`
- head slot k = 1, 2: `A = cd + 496 + 640*k`, `B = cd + 3728 + 464*k`; `token = (int8) *(A + 513)` (= `cd + 1649`,
  `cd + 2289`; negative = no graph token, skip); `state byte = *(B + 0)`
- ctx, 24 bytes, exactly as `sub_82719900` / `sub_82729330` / `sub_8272AE58` build it on their stack at r1+96:

| ctx offset | type | value |
| --- | --- | --- |
| +0 | f64 | `*(world + 400)` (copy the 8 bytes) |
| +8 | u32 | object |
| +12 | u32 | world |
| +16 | u32 | `*(world + 428)` |
| +20 | f32 | `*(world + 412)` |

**Recipe B-1 (the faithful one): do what the game does, from our hook on `sub_82716A58`, after the original returned.**
```
if (flag set by the touch test for head k) and world != 0 and token >= 0 and *(B+0) == 4:
    saved = ctx.r1;  ctx.r1.u32 = saved - 128;          // a frame of our own: the callee writes below r1 and
    c = ctx.r1.u32 + 96;                                //   may park arguments in r1+20..+84
    write the 24 ctx bytes at c
    ctx.r3 = cd + 80; ctx.r4 = c; ctx.r5 = token; ctx.r6 = 1;
    __imp__sub_82728B20(ctx, base);
    ctx.r1 = saved;
    *(B+0) = 7;  *(cd + 12) |= 2;                       // then the game sends the end (21) itself at the end-tick
```
Save and restore every register the hook's caller still needs (r3 at least; simplest: copy the whole `ctx` before,
put it back after). Only when state == 4: in any other state the head is busy (attack, devour ...), and state 7 would
be wrong for it.

**Recipe B-0 (zero-code-risk fallback): `*(cd + 420) = *(cd + 416)`** in the same hook *before* the original. The
game's own check then fires on that tick for every head that is in state 4 (both heads, not one), with its own
random pick, sound and end. Two guest writes, no call.

Whether a hiss is HEARD with either recipe depends on the sound keys of the `hrt` animations `[hypothesis]`; if not:

### B3. Just play a sound `[measured: the call inside sub_82728B20]`

World vtable + 728, as the game calls it:
`r3 = world, r4 = u16 *(object + 368), r5 = sound number, r6 = 0, r7 = 0, r8 = &zero vec3 (3 f32), r9 = -1,
r10 = &second zero vec3, f1 = 1.0, stack word r1+84 = &first zero vec3, stack word r1+92 = 0`. The game does it only
when `ctx.object != 0` and `world vtable + 44 ()` returns non-zero. Build the two vectors in a frame of our own, as in B-1.

The name table at `0x82A48DA4` (13 pointers; number i lands as u16 at `cd + 460 + 2*i`) `[measured]`:
0 SOUND_REACH, 1 SOUND_GRAB, 2 SOUND_GRAB_FLESH, 3 SOUND_HOLD, 4 SOUND_RETURN, 5 SOUND_RETURN_FLESH, 6 SOUND_DEVOUR,
7 SOUND_BRTH_SFT_DH1, 8 SOUND_BRTH_SFT_DH2, 9 SOUND_BRTH_HRD_DH1, 10 SOUND_BRTH_HRD_DH2, 11 SOUND_WHISPER,
12 SOUND_REFILL. **No hiss, pain or growl.** Ready-made choices: hard breath of that head (`cd + 478` DH1,
`cd + 480` DH2) or the whisper (`cd + 482`).

A number for a name: **`sub_82343BA0(r3 = mapdata, r4 = guest pointer to a zero-ended name)`**, returns the number in
r3; `mapdata = *(world + 432)`. It is the very call the class uses to fill the table above (`sub_82714488`). Write the
name (`gam_drk_dhead_shorthiss_01l`, `..._hiss_01r`, `..._pain_01l` ...) into our frame, call once, keep the number.
`[hypothesis]`: that a name asked for after map start gets a playable number (the game asks at spawn time); the waves
themselves are loaded since the animation keys use them. Game thread only (same hook).

### B4. Which head is which `[inferred-static]`

Slot 1 = token byte `cd + 1649` = DemonHead1 = the `r` sounds = "Rgh" = **hugin (48 bones)**; slot 2 = `cd + 2289` =
DemonHead2 = `l` = "Lft" = **munin (47)**. Graph side: token 0 starts block 1 (idle `MH2_Hugin`), token 1 block 2.
That slot 1's token byte holds 0 and slot 2's holds 1 is the expected order, not read: log both bytes once.

---

## C. LOOK (optional) `[inferred-static]`

No look-at target point was searched for (out of time). What turned up for free: the graph has canned "talk to
player" turns: munin's impulses (3,24) = turn to the player, (3,17) = hold, (3,18) = turn back, and
`Look Fwd` / `trn` / `turn back` sequences exist for both heads. The character code `sub_82719900(object, on)` sends
(3,17) to both heads (on) or the end 21 via `sub_82728B20(.., 0)` (off). They are fixed animations, not aimed at a
point, and hugin's side of the table did not read cleanly. Turning the head at the palette (ours) stays the better
route for "looks at Jackie's head".

## What a run has to show (nothing above was run)

| claim | check |
| --- | --- |
| state + 32 tints the head | A-1 with 0xFFFF0000: head (or its glow) turns red; with 0xFF000000: goes black |
| glow layers can be forced per head | A-2: only the touched head's tattoos light |
| `sub_82716A58` runs every tick with the Darkness out | count the hook's calls per second |
| B-0 makes both heads flinch, and whether it is heard | set the counter once, watch and listen |
| token bytes are 0 and 1, state byte idles at 4 | log `cd+1649`, `cd+2289`, `cd+4192`, `cd+4656` |
| `sub_82343BA0` gives a playable number late | play it; silence = not precached |

Scratch files (graph and animation table dumps, `xah.py`, `chain.py`) were left in the session's scratch folder only.
