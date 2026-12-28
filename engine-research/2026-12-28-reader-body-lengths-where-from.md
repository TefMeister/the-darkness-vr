# Where the arm solve takes its bone lengths from, and how to give it new ones (DRK-039, the Body tab's LENGTH and SHOULDER)

> Folded into ENGINE-DOSSIER section 6x on 2026-12-28 (/lm). The composer line of its answer 2 was then seen live: 1.250.

2026-12-28, the static reader beside a live session. The game was not touched. Speaks to
`engine-research/2026-12-28-body-length-and-timings-plan.md` section 3 (its table of three), and to ENGINE-DOSSIER section
6i ("What is NOT established": the runtime pivot's `.w`).

## In plain English

1. **The lengths are not stored anywhere.** Every time it runs, the solve measures the arm as it stands: it works out where
   the shoulder, elbow and wrist are and takes the distances. Each of those places is made from TWO things: the joint's
   fixed bind point (shared skeleton record) carried by the **parent** bone's composed matrix of this frame. So the answer
   is rows 1 and 2 of the plan's table together; row 3 (numbers in the IK object) is wrong.
2. **The joint's own "moved by" (local row 3) is NOT looked at by the solve**, though the composer does use it. So the
   plan's row 2 as written (shift the child, compose, solve) does not work: the solve still sees the old upper arm, and it
   wipes the hand's shift itself. The hand would miss the controller by up to about 4 units (10 cm) at +25 %.
3. **The composer uses row 3, and it is subtracted.** To move a bone by +d, write **minus d**. The pivot's `.w` is the
   switch, and the game sets it to 1 for every bone, so it always counts.
4. **The skeleton records are shared** by everything that uses the same model file. Leave them alone. The per-frame
   matrices belong to one character's instance: safe to write.
5. **The way that works:** just before the solve, show it a longer arm (move two composed matrices, for its eyes only) and
   put the elbow shift in the forearm's local. Let it solve. Then stretch the bones with the scale step b118 already has.
   The shoulder is the same trick one bone up: move the collar's composed matrix for the solve, put it back after.
6. **It costs one more arm compose per arm per frame**, only when a length is asked for.

How sure: the reading is from the generated code. The recipe was also run as sums, by a small interpreter over the game's
own generated instructions with the player's real skeleton records (16 arm poses per line). That is not the game: nothing
here has been seen live.

## The answer to each question

### 1. Where the two lengths come from

`sub_821EE4E0` (`darknessrecomp_recomp.52.cpp:2682-4917`). The chain byte picks root / middle / end: 0 = 18, 19, 21 (grip
23), 1 = 13, 14, 16 (grip 22). For each of the three it makes a point with `sub_82114670(out, pivot, matrix)`, which is
`point = pivot * matrix` (row vector, translation added). The end joint, at :3472-3492:

```
lwz r11,12(r30)        ; *(skel+12)
lwz r9,36(r31)         ; *(SI+36) = the composed matrices
add r10,r11,r28        ; r28 = 48 * bone
addi r4,r11,16         ; the bone's bind pivot
lhz r10,44(r10)        ; its PARENT's number (record +28)
rlwinm r11,r10,6,0,25  ; * 64
add r5,r11,r9          ; the PARENT's composed matrix
bl 0x82114670
```

The same for the middle (:3545) and the root (:3607). Then, in the block after `loc_821EECFC`, the two differences are
squared, summed and square-rooted: f27 = |middle - root|, f18 = |end - middle|, f19 = |target - root|, and
`fadds f9,f18,f27 / fcmpu cr6,f9,f19` is the reach test. `[inferred-static 2026-12-28]`

    upper arm = | P(fore) * W(upper) - P(upper) * W(collar) |      forearm = | P(hand) * W(fore) - P(fore) * W(upper) |

(P = pivot in the shared record, W = composed matrix of this frame.)

- **From the IK block the solver itself reads only the chain byte** (`lbz r11,8(r18)`, r18 = IK+32). Every float from IK+32
  on set to junk left both lengths unchanged in the sums. `[inferred-static 2026-12-28]`
- **One more input:** the float at character+10396 (r8 of the solver; `lfs f0,10396(r17)`, :3612). When it is not 0 the
  solver pulls the joints together before measuring. The constructor sets it to 0 (`sub_821A3228`). In the sums 0.02
  there already makes the hand miss by 0.2 units, so it is 0 while the hands land right `[hypothesis]`; worth one log line.
- **No local matrix's row 3 is read by the solver or by its aim step `sub_821EF450`** for placing a joint. The aim step
  reads its bone's own row 3 only to put it back unchanged. `[inferred-static 2026-12-28]`
- **The solver writes the hand's local row 3 as 0, 0, 0**, twice (before measuring, and at the end before the last
  compose). A forearm length kept there before the solve is lost. `[inferred-static 2026-12-28]`

What each change did to the lengths the solve used (upper 8.800, forearm 8.400 untouched):

| changed before the solve | upper | forearm |
| --- | --- | --- |
| shared pivot of 19 moved by +25 % of the upper arm (19 only) | 11.000 | 6.565 |
| shared pivot of 21 moved by +25 % of the forearm (21 only) | 8.800 | 10.500 |
| local row 3 of 19, arm composed again (the plan's row 2) | **8.800** | 10.378 (wrong) |
| local row 3 of 21, arm composed again | 8.800 | **8.400** |
| composed row 3 of 18 moved by d1, of 19 by d1 + d2 | 11.001 | 10.500 (right) |

`[inferred-static 2026-12-28]` (offline sums on the generated instructions, not the game)

### 2. Does the composer use a local's row 3, and does the pivot's .w decide it?

**Yes and yes; and .w is 1 for every bone, so row 3 counts everywhere.** `[inferred-static 2026-12-28]`

- `sub_82420678` (`recomp.10.cpp:11057-11412`): `row3' = p - (p.x*L0 + p.y*L1 + p.z*L2 + p.w*L3)`, w forced to 1. The .w term
  is `vmaddfp v7,v30,v31,v7` (v30 = local row 3, v31 = pivot.w splat). **The sign is minus.**
- `.w` is set by the record array's constructor `sub_824234D0` (`recomp.132.cpp:11126`): `lvx128 v0,r0,r7 / stvx128 v0,r11,r29`,
  r7 = 0x82A47230, which holds (0, 0, 0, **1.0**) in the image. The loader `sub_8241E1E0` then writes only x, y, z from the
  file, and the skeleton-scale step in `sub_82632928` multiplies only x, y, z.
- **There is a second composer, `sub_824208D8`** (`recomp.91.cpp:11650`), which the solver uses for the upper arm and forearm
  (r7 = how many further bones to do). Same sums, but it always takes row 3 in full and never looks at .w. With .w = 1 they
  agree.
- **The animation evaluator `sub_82420B88` says what row 3 means:** `vsubfp v11,v3,v11` with v3 = 0, so local row 3 = **minus**
  the bone's movement track, or (0, 0, 0, 1) when the bone has none (record +32 = its movement slot, +30 = its rotation
  slot). In the player's file only bones 0, 1, 20, 22, 23, 24, 25, 26 of the first 27 have a movement slot: **no arm bone
  and no hand does**, so the game's own row 3 there is 0 and is ours to use. It is written again at every evaluation.
- **Also settled: both composers take a 3x3 that is no pure turn.** They are plain matrix products, nothing is normalised;
  a hand local scaled 1.25 composes to rows of length 1.25. So b118's PROOF line should read 1.25. The game does it too:
  `sub_821CEC18` composes the whole body under a uniformly scaled root when character+10400 is not 1.

### 3. Who shares the records?

**One skeleton per loaded model file, shared by every object that uses that model.** `[inferred-static 2026-12-28]`

- `sub_82632928` makes one 2200-byte skeleton while loading a model and keeps it, ref-counted, at (model part)+44, i.e.
  model+72; the model class's getter (vtable 0x8208DE0C, slot +72 = `sub_825B96D0`) is `lwz r3,72(r3) / blr`. Nothing copies it
  per character.
- An instance (SI) has its own heap arrays: `sub_8241F860` allocates locals at +32 and composed at +36. These are private.
- Who uses Jackie's: at least the player's two tied objects, which come from the one model file `j_e_noguns.xmd`
  `[hypothesis: that both really point at the same loaded model was not traced]`. NPCs have files of their own (dossier 6i).
- Other code reads arm and hand pivots by fixed number as well (`sub_821B8300`, `sub_821BA330`, `sub_821C05D0`; about ten more
  match the same pattern but were found by a text search and not opened, so some may be something else). A write
  there would reach all of them.

### 4. Which route

**None of the three as written. It is row 2's instance matrices, but the COMPOSED ones, for the length of the solve only.**

- Row 1 (move the shared pivots of the child and all below): the solve and the composer agree and the hand lands, but the
  skin does not follow (off by the whole added length, 2.2 units at +25 % upper arm). The plan's cure, the same shift in row 3,
  would have to turn with the forearm's own local turn, which the solve is still changing. Shared as well. Drop it.
- Row 2 as written: the hand misses by up to 4.3 units at +25 % / +25 %.
- Only stretching after the solve: misses by up to 4.1 units (what the plan warned of).

## The recipe

Place: the hook that exists, `REX_HOOK_RAW(sub_821EE4E0)` in `vr_hand_ik.cpp`, after the rotation rows are written, around
`__imp__sub_821EE4E0`. Only for chain byte 0 or 1 **and only when r5 is the same SI that AfterIk gets (`g_player_si`)**: the
hooks feed both of the player's objects but the Body step runs on one, and the two halves must go together.

| | collar c | upper u | forearm f | hand h | grip g |
| --- | --- | --- | --- | --- | --- |
| chain 0 | 17 | 18 | 19 | 21 | 23 |
| chain 1 | 12 | 13 | 14 | 16 | 22 |

Addresses: pivot P(b) = `*(skel+12) + 16 + 48*b` (skel = r4); local L(b) = `*(SI+32) + 64*b`; composed W(b) = `*(SI+36) + 64*b`
(SI = r5); row 3 = +48 of either (write x, y, z, leave the fourth float). Target = r6, its place at r6+48.

With a = upper arm factor, b = forearm factor, e = hand size:
`d1 = (a-1) * (P(f) - P(u))`, `d2 = (b-1) * (P(h) - P(f))`, `s` = the shoulder shift, e.g. `(k-1) * (P(u) - P(c))`. All in bind axes.
"`v * W`" below = v through W's 3x3 only. File lengths: collar to shoulder 5.296, upper arm 8.800, forearm 8.400, wrist to
grip 2.654.

**Before the original, in this order**
1. Hand bigger or smaller (e not 1): target place -= `(e-1) * (P(g) - P(h))` through the target's three rows.
2. Keep W(c) row 3; then W(c) row 3 += `s * W(c)`.
3. L(u) row 3 = 0. L(f) row 3 = **-d1**.
4. Compose from u with W(c) as parent (`sub_82420678`, the poser link's `Compose`).
5. For the solve's eyes only: W(u) row 3 += `d1 * W(u)`, W(f) row 3 += `d2 * W(f)`.

Call the original. It measures a * 8.8 and b * 8.4, aims, and rebuilds W(u) and W(f) from the locals itself, so step 5 leaves
no trace; the forearm's -d1 survives its aim step.

**After the original**
6. Put W(c) row 3 back.
7. L(u) row 3 = **-s**. L(f) row 3 = **0**.
8. Nothing to compose here: in AfterIk give `ScaleChain` the ALONG factor it now fixes at 1 (`ScaleRows(dr, a, across, ..)` for the
   upper arm with inverse `1/a`, `1/across`; the same with b for the forearm) and let the existing compose from u run. `want`
   must also be true when only a length or the shoulder is set.

The scale along the bone moves the next joint by itself (its pivot sits on the stretched line), so the skin is stretched
evenly. The other finish (keep L(f) = -d1, set L(h) row 3 = -d2, no along scale) lands the hand equally well but opens the
extra length all at the elbow and wrist, where only the blended skin covers it; which looks better is a look
`[hypothesis]`.

**The shoulder alone** is steps 2, 3, 4, 6 and 7 with d1 = d2 = 0.

Sums on the generated instructions, 16 poses a line, grip against the wanted place, in units:

| case | grip off, worst | upper | forearm |
| --- | --- | --- | --- |
| nothing asked | 0.0001 | 8.800 | 8.400 |
| a = b = 1.25, stretched only after the solve | 4.06 | 11.000 | 10.500 |
| a = b = 1.25, the plan's row 2 | 4.28 | 11.000 | 8.400 |
| **recipe**, a = b = 1.25 with a shoulder shift, widths 1.3 / 0.8 and hand 1.25 | 0.0001 | 11.000 | 10.500 |
| **recipe**, a 0.7, b 1.4 | 0.0001 | 6.160 | 11.760 |
| **recipe**, a = b = 1.4 at 98 % of the new reach | 0.0001 | 12.320 | 11.760 |

The hand's turn stayed right and the collar was put back exactly in every line. `[inferred-static 2026-12-28]`

## How the run proves it

Read at the end of AfterIk, per arm, from the composed matrices; put in `limbs.*`:

1. `limbs.grip_off` = | P(g) * W(h) - the target's place as it was BEFORE step 1 |. **Under 0.05 units.**
2. `limbs.upper_len` = | P(f)*W(f) - P(u)*W(u) | = 8.80 * a; `limbs.fore_len` = | P(h)*W(h) - P(f)*W(f) | = 8.40 * b.
3. **The control that must fail:** a switch (say `limbs.solve = 0`) that skips steps 2 to 7 but keeps the stretch. At +25 % /
   +25 % the grip must go off by units, not hundredths. If it does not, the reading is wrong: stop.
4. Judge only frames where the hand can reach: | target - shoulder | under 8.8a + 8.4b.

What each failure means: lengths right but grip off by a steady amount = the solve was not told (wrong SI or chain, or
character+10396 not 0); off only at full stretch = out of reach; numbers right but the picture unchanged = the drawn body is the
other object (DRK-004); upper_len too long by d1 = step 7 was missed.
One log line first: P(19)'s fourth float must read 1.0, and P(19) about (-1.19, 12.38, 40.19).

## Two things found on the way, about b118 as it is built

1. **A bigger hand moves the grip off the controller.** The wrist stays, but the grip point is 2.654 units out from it, so at
   1.25 it lands 0.66 units (about 1.7 cm) further out. Step 1 above cures it and needs nothing else of the recipe.
   `[inferred-static 2026-12-28]`
2. **Widths can wreck the arm in a frame where no hand is fed.** `sub_821CED18` calls `sub_821B8300` (the game's own hand IK, the
   same solver) when `sub_821BF988` returned 0, and the hook has run AfterIk by then, so that solve starts from scaled locals. Its
   aim step uses the transpose as the inverse, which is only right for a pure turn: with widths of 1.25 the grip was off by
   up to 7.8 units and the hand's rows grew to 3.8 times in the sums. It needs widths set, both hands unfed (controllers asleep
   or untracked) and the game's hand IK wanting a hand at that moment; how often that happens was not looked at. Cure: when
   the original returns 0, do the Body step after `sub_821B8300` instead. `[inferred-static 2026-12-28]`

"A frame drawn twice" is not a worry in normal play: in the same call, `sub_821CED18` evaluates the locals again
(`sub_824220E8`) before the hands. The path that skips it is taken when bits of character+10320 are set, which looks like the
ragdoll `[hypothesis]`. After the hands, that function only re-evaluates the head (start bone 11) and writes bone 24.
`[inferred-static 2026-12-28]`

## Read, and not read

- **Read whole:** `sub_821EE4E0`, `sub_821EF450`, `sub_82420678`, `sub_824208D8`, `sub_821BF988`, `sub_821BC360`, `sub_821CEC18`, `sub_82420B88`,
  `sub_824234D0`, `sub_8241E1E0`, the small matrix helpers; the player's skeleton records from the game's own file.
- **Read in part:** `sub_821CED18` (the order of its calls and the parts round the hands), `sub_821B8300`, `sub_82632928`,
  `sub_82165D20`.
- **Guessed, not read:** that character+10396 is 0 in play; that both player objects share one loaded model; how the stretched
  skin looks at the elbow; what the bits at character+10320 stand for.
- The interpreter used exact square roots where the console uses an estimate that it then refines, and ordinary sine, cosine and
  arc cosine for the game's own.
