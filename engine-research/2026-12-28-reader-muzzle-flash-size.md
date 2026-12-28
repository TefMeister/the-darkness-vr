# The muzzle flash: what draws the bright burst, its clock, and one live size (DRK-080)

Static read, 2026-12-28, asked by the live session. Nothing was run, built or changed. `[inferred-static 2026-12-28]` =
read in the recompiled game code; `[measured]` = read straight out of the game's `FXEffect.xcr` / `Sv.xcr`; `[hypothesis]`
= a guess. The live numbers quoted are the live session's own (b126, .50 pistol, n=1 each).

Supersedes, for the size: section 3 of the DRK-080 part in `modding-notes/2026-12-27e-...md` (scaling at load). Corrects
section (b) of `2026-12-28-reader-timings-game-half.md`: the clock at record+24 is **not** the burst's clock.

## The short answer

1. **The burst is the three CONE layers of the gun's effect in their first 0.02 s.** The .50's cones have an outer
   radius of 5, 5 and 3.5 units, so 10 units across, about as wide as the gun is long. For the first 0.02 s they wear the
   picture `MuzzleDE001_002`, then `MuzzleDE001_003` for 0.10 s while fading to nothing `[measured]`.
2. **It has its own start time.** The effect sits in the record's list of timed effects (record+80, drawn by
   `sub_821D5360`); its age is now minus a start kept in that list, not the clock at record+24.
3. **To hold it:** in the hook you already have on `sub_821D4E18`, set `now` = that start + a, with a between 0 and 0.02 s,
   and never exactly 0.
4. **To size it:** hook the draw of the cone (`sub_824D53C8`), the beam (`sub_824D0490`) and the square (`sub_824D3EA8`);
   for the player's gun, and only for layers living under half a second, multiply the layer's size numbers by the setting,
   call the original, put them back. Smoke, light and other people's guns stay as they are.

## 1. Why the held shot showed no burst

`[inferred-static 2026-12-28]`

- A held gun's record keeps a list of effects at +80. Per effect i: start, a double at `*(record+84) + 8 + 8i`; life, a
  float at `*(record+88) + 4 + 4i`, always 2.0 s; an instance of its own, a pointer at `*(record+92) + 4 + 4i`; the model
  number, u16 at `*(record+96) + 4 + 2i` (0 = never started). The count is the u32 at `*(record+80)`.
- `sub_82164768` starts one. It is called only from the client's message function `sub_821570E8`, for an animation event
  whose text gives the effect's number and the hand. So the burst is started by an event in the fire animation, while
  record+24 is set by the shot's own message (4266). Two clocks, two moments.
- `sub_821D5360` draws it: age = now - start, 0 when now is before the start, nothing once the age is over 2.0 s.
- **At age 0 the cones and beams are not drawn at all** (both leave when the age is not above 0). The layers that keep a
  history, the smoke strip and the smoke square, still are.

That fits your numbers `[hypothesis, arithmetic]`: the burst stood at port frames 1.2 to 2.6, which is 1.4 frames, against
1.2 frames for 0.02 s. With `kick.flash_lead` at about -2.4, record+24 lies near port frame 2.4, so the burst began about
1.2 frames before that clock's zero and was over at its frame 0.2. Every age you held (0 and up) came after the burst or
right at its end. The wisps are then the second cone picture fading, plus the smoke.

**The one reading that settles it:** log (start - record+24) x 60 at a shot. Expected about -1.2.

## 2. The hold

In the `sub_821D4E18` hook (vr_shot_clock.cpp), for the player's record:

- take the newest start S over the effects whose model number is not 0;
- write `now` = S + a to r9's double, as today, and put the old bits back after the call;
- a = the wanted frame / 60, at least 0.001. a = 0.010 = the full burst, for as long as it is held; a = 0.03 to 0.11 = the
  second picture fading.

Nothing in the record is written. The smoke stands still too, since it is given the same `now` `[hypothesis]`.
The clamp at 0 (`std::max(0.0f, g_now.frame + g_flash_lead)`) is what keeps today's hold away from the burst.

## 3. Where the sizes are read

`[inferred-static 2026-12-28]` The effect model's draw `sub_824DC0B8` calls each layer's own draw with r3 = the layer and
r4 = the model's work block. Layer names were matched to their makers by the order of the text compares in `sub_824D8BA8`.

| Layer | Its draw | Size numbers in the layer (pointer to: u32 count, then floats) |
| --- | --- | --- |
| CONE | `sub_824D53C8` | +72 outer radius, +76 inner radius, +92 height |
| BEAM | `sub_824D0490` | +80 width, +84 length |
| QUAD | `sub_824D3EA8` | +72 width, +76 second width, +100 height |
| BEAMSTRIP (smoke strip) | `sub_824D6E48` | leave alone |
| PARTICLESOPT (sparks) | another way, not read | leave alone |

(The 2026-12-27 note's list of makers did not say which is which: `sub_824D2828` makes QUAD, `sub_824D51F0` CONE,
`sub_824D6A10` BEAMSTRIP.) For every layer, **+16 is its whole life in seconds** (the sum of its DURATION numbers).

**Life tells flash from smoke.** In all 14 `MUZZLEFX_` entries the cones, beams and flash squares live 0.08 to 0.36 s, the
smoke and haze squares 1.0 s or more, the smoke strip 0.8 s `[measured]`. So: scale only when +16 is under 0.5. The shotguns
need the QUAD hook: part of their flash is flat squares 4 to 18 wide that live 0.12 s `[measured]`.

## 4. Whose gun it is

`[inferred-static 2026-12-28]` The same effect model is shared by everybody who fires that kind of gun, and the drawing
happens later, from a queue, so "inside `sub_821D4E18`" is no answer. The instance pointer is: `sub_821D5360` hands it over
in the drawing state (+84), the queue copies the state with it, and the work block points at that state (+352). All 14
entries have a history layer, so I expect every flash to have an instance `[measured for the entries, hypothesis for the
rest]`; skip the scaling when it is 0.

- In the `sub_821D4E18` hook, for the player's records (right and left): keep the pointers `*(record+92) + 4 + 4i`.
- In the layer hooks: `inst = u32[u32[r4 + 352] + 84]`; it is the player's when it is one of the kept ones.

The u16 at the state's +16 is a random seed, not the owner. Do not use it for this.

## 5. The smallest hook

One helper used by the three hooks, `flash.size` (1.0 = the game's own, 0.2 to 1.0):

1. size is 1, or the life at layer+16 is 0.5 or more, or the instance is not the player's: call the original, done.
2. For each size pointer in the table above that is not 0: read the count (refuse more than 8), keep the floats' bits,
   store float x size.
3. Call the original. Put the kept bits back.

Changing the shared numbers for the length of the call is no new risk between threads: the game itself fills one work
block per model at every draw, so two threads cannot be drawing the same effect model at once
`[inferred-static 2026-12-28]`. Keep the pointers from step 4 in atomics; they are written on the drawing threads that
queue and read where the queue is drawn.

**Not touched:** the light. It is made by `sub_821984A0` from the two-tick marks at CD+9732 / +9736, with the item's
`MUZZLE_LIGHT_RANGE` and colour, and lasts about 3 ticks `[inferred-static 2026-12-28]`. If the hand and gun still go white
with a small flash, that is the light, and a second setting belongs there.

## 6. Checks, in order

1. The hold: a = 0.010, one shot. The burst must stand. This proves the clock.
2. With it held, `flash.size` 1.0, 0.5, 0.2: the near-white points must fall by about the square of the size (1, 1/4, 1/25)
   while the smoke stays the same. Held, this needs no luck with timing.
3. The control: another person's shot at size 0.2 must look as before.
4. A shotgun and a rifle: the squares and the 70-unit beams.

## Not found, said plainly

Why the animation's event comes before the shot's own clock (not read, and only inferred from your numbers); how the spark
layer takes its size; whether the two extra models drawn by `sub_821D4E18` itself (record+44 to +48) are used by any gun.
