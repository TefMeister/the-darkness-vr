# The gun that turns in the hand by itself: Jackie's idle gun play, what starts it, how to stop it

Static reader, 2026-12-28. Nothing was run, nothing measured live. Read from the generated code, the game's own
registry (`Sv.xcr`) and the animation files (`agjackie.xah` and the pistol, rifle and pager `.xsa`).
Tags: `[inferred-static 2026-12-28]` = read in the code or the data; `[measured from the files]` = worked out from the
animation data; `[hypothesis]` = a guess, said as one.

## Short answer

- It is a feature of the game with its own settings, called **GUNPLAY** in the player's template: Jackie plays with his
  pistols when he stands still. Five moves, picked at random: spin it, check the safety, work the slide, shift the
  grip, cock the hammer.
- It is started by **one timer on the player's server character** in `sub_8211FC10`: at least 10 s after the last one,
  plus 2 s, plus a random bit (about a second). That is the 12 to 13 s you saw.
- **The stop is one number, written from a hook we already have**: in the `sub_8211C540` hook (vr_holsters.cpp), after
  the player test, write `0x3FFFFFFF` to `chr + 1656`. The game then always thinks the wait is not over. Nothing else
  reads that field. No animation, no graph and no bone is touched.
- Do **not** hold bone 22. Drawing, putting away, melee, reload, crouched firing and two of the close kills turn it on
  purpose.

## 1. What starts it

### The code

`sub_8211FC10` (r3 = the server character; r31 = character, r25 = CD = `*(character+396)`), addresses 0x82122180 to
0x8212238C, once per game tick `[inferred-static 2026-12-28]`:

| Character field | What it is | Template key | Value |
|---|---|---|---|
| +1640 | list of allowed moves (u16 each; count at list+4, data at `*(list+24)`) | GUNPLAYTYPES | 1,2,5,8,9 |
| +1652 | "last time it happened" (game tick) | (set to now when he is created) | |
| +1656 | the wait before it may start, in ticks | GUNPLAYSAFEDELAY | 2.0 s |
| +1660 | how random the start is, in ticks | GUNPLAYSPREAD | 5.0 s |
| +1664 | the pause after one has played, in ticks | GUNPLAYREACTIVATEDELAY | 10.0 s |

The offsets were read in the code and the keys and values in the registry. Which key belongs to which offset is
`[hypothesis]`: the code knows keys only as hashed numbers (0x053ADDAE for +1656, 0xEE0B641F for +1660, 0xA8EB0DD7 for
+1664) and I could not reproduce the hash. The pairing follows from what each field does, and it gives your 13 and
12 s gaps.

The rule, with now = `CD+32`:

```
elapsed = now - (+1656) - (+1652)
start only if  list count > 0  and  elapsed > 0  and  elapsed * rand() > (+1660) * rand()
then:  (+1652) = now + (+1664)
       CD+100 property block, int 56 (byte +228) = a random entry of the list
       impulse {type 17, value 0 or 1, half and half} into the body graph CD+64, by sub_8219C6F8
```

So the gap is 10 + 2 s plus a short random time.

It is held back (not put back) while any of these is true `[inferred-static 2026-12-28]`:

- `CD+10386` is 0xFFFF (a resource number from the template; meaning not decoded);
- `CD+7664` bit 4 is set (meaning not decoded);
- byte property 19 (`*(CD+104)+23`) is set: the game's own hand solve `sub_821B8300` sets it from its two arm states
  (`CD+4384` +1392 and +1394, over 4 or equal to 3);
- `CD+10050` or `CD+10051` is not 0 (they are also added into the graph's gun-kind properties, below);
- float property 18 (`*(CD+96)+76`) is 0.8 or more: the length of a two-part movement vector from `sub_821A5C68`, so
  "he is moving".

**Because moving only holds it back, the clock runs on while you walk: stop after a long walk and it can start within
a second or so.**

### What puts the clock back

| Where | When | To |
|---|---|---|
| `sub_8211C540` (0x8211D01C) | a fresh press of button bit 1 or bit 2 (the two fire buttons) that the arm accepts | now |
| `sub_821991C8`, called by `sub_8218B4C0`, `sub_82162060`, `sub_82193C90` (two places), `sub_8211FC10` (when byte `CD+7112` is over 38), and `sub_8214D938` for messages 4338, 4339, 4368 | not decoded one by one; `sub_8218B4C0` is on the shot's path `[hypothesis]` | now |
| `sub_82184D88` | called from the button code; not decoded | now + 5 s |
| `sub_8214D938` (0x82151B58, 0x82155164) | two scripted-animation messages | now + 15 s; now + the message's own time |

All keep the later of the two times, except the 15 s one, which simply sets it. **None of these places reads the look
stick or the head**, so looking around neither resets it nor holds it back `[inferred-static 2026-12-28]`; I searched
for direct writes to +1652, so a write through a computed address could have been missed.

### In the animation graph

The player's graph is `AnimGraphs\AGJackie` (registry, ANIMGRAPH2 / GRAPH1 of the PLAYER templates). Impulse 17 is
answered only in the pistol block (graph block 1) `[measured from the files]`:

- value 0 -> switch 7, on int property 25 (right gun's kind); value 1 -> switch 8, on int property 26 (left gun's kind);
- kind 1 (and any unknown kind) -> all five moves; kind 2 -> four (no hammer); kinds 3 to 6 -> nothing;
- then a switch on int property 56, the number drawn above.

| Number | Move | Length | States (right, left) | Gun bone 22 turns | Hand turns |
|---|---|---|---|---|---|
| 1 | Spinn_cal50 | 0.70 s | 31, 32 | 152.9 deg | 28.8 |
| 2 | CheckTheSafety | 4.60 s | 33, 34 | 21.5 | 54.1 |
| 5 | Grip | 1.50 s | 37, 38 | 14.1 | 7.7 |
| 8 | CockTheHammer | 4.90 s | 39, 40 | 32.4 | 25.3 |
| 9 | Slide | 4.77 s | 35, 36 | 39.7 | 95.7 |

The five numbers in the graph's switch are exactly the five in GUNPLAYTYPES, which is what ties the two together.
Your "gun right out of the fingers" fits number 1, "about 20 degrees" fits 2 or 5 `[hypothesis]`. That value 0 is the
right hand and 1 the left is `[hypothesis]` (from the property order). The hand's own turn is hidden by our hand
target; the gun's turn in the hand (bone 22, a child of the hand) and the fingers are not, which is what you see.

No other block answers impulse 17, so **a long gun should never do this**.

### For whom

Only the 80 PLAYER entries carry the GUNPLAY keys, plus five others (four AI entries, from their names stand-ins for
Jackie, and one test entry). Everybody else has an empty list and the code steps over it `[inferred-static 2026-12-28]`.
So it is Jackie's alone, not the enemies'.

## 2. The smallest way to stop it, safest first

**A. Keep the wait from running out (recommended).** In the existing `REX_HOOK_RAW(sub_8211C540)` in vr_holsters.cpp,
beside the other per-tick calls, after the `kPlayerVtable` test:

```
chr + 1656 (u32):  if it is not 0x3FFFFFFF, remember it, then write 0x3FFFFFFF
switch off      :  write the remembered number back
```

- Only the player: that hook already tests the player's class.
- `elapsed` is then always far below 0, with no overflow (now is small beside 2^30).
- +1656 is read in one place only, `sub_8211FC10`; I found no other reader of it on a character.
- The template sets it again at a spawn or a level load, so compare each tick, do not write once.
- Give it a switch (for example `body.gunplay`, default off in VR), so it can be compared live.

**B. Swallow the order.** Hook `sub_8219C6F8` (r3 = graph `CD+64`, r5 = type << 16 | value) and return 0 when r3 is
the player's graph and the type is 17. As harmless, but a new hook on a function ten other places use. Only if A fails.

**C. Take the states out of the graph** (tokens 101 and 102 of the loaded graph). Works, but it edits a shared resource
in memory and must be redone at every load. No gain over A.

**D. Hold bone 22 still.** Not advised. These moves turn it on purpose (degrees) `[measured from the files]`:

| Move | Bone 22 turns |
|---|---|
| Drawing, right hand | 135.7 standing, 130.4 crouched |
| Drawing both | 38.0 (short version), 4.9 crouched |
| Putting away | 16.9 both (short); crouched 136.7 both, 128.0 right |
| Reload | 4.9 both standing; crouched 85.6 both, 176.5 right |
| Melee | 177.7 and its loops and changes 7.5 to 179.9 |
| To pistol from another hold | 100.2 standing, 74.1 crouched |
| Firing, crouched | 5.5 to 8.2 (0 standing) |
| Close kills with two pistols | 60.0 and 26.8 in the two "DPis" ones; 0 in the other 18 killer moves |
| Rifle: draw, pick up, put away | 24.6; 60.6 / 56.7; 45.1 / 116.9 |
| Rifle: starting to walk or stopping | 33.7 to 62.3 in some |
| Rifle: hurt, single shot, close kills | up to 21.6; 3.1; 30.4 and 9.6 |

It is at rest (0) while standing, walking, running, jumping, firing upright, and in the pager moves. If the hold is
ever wanted, tie it to "int property 56 was just set and the timer fired", never to all the time.

## 3. Live checks, cheapest first

1. **Read only.** With `gread` on the player's character: `*(chr+1640)+4` should be 5, and +1656 / +1660 / +1664 should
   stand as 2 : 5 : 10. Any other proportion means I paired the keys wrongly. Then watch +1652: it must jump about 10 s
   ahead of `CD+32` at the very moment the gun turns. That is the proof of the cause.
2. **One write, no build** (DK_GWRITE=1): `chr+1656 = 0x3FFFFFFF`, stand still 60 s with a pistol. Expected: no turn at
   all (about four without it). Write the old number back: the next one should come within about 3 s, because the clock
   ran on. That on / off / on is the test to trust.
3. **Two predictions that would catch me out:** the same minute with a long gun, switch off: nothing. And one shot, then
   stand still, switch off: the first one about 3 s after the shot, not 12.
4. **After the build:** draw, put away, reload and melee once each, upright and crouched, with the switch on. They must
   look as before (A does not touch them, so this is a check on the reading, not on the bones).

## Not decoded

`CD+10386`, `CD+7664` bit 4, `CD+7112`; what each caller of `sub_821991C8` stands for; the hash of the template keys;
the readable names of the graph's states (not in the shipped data).
