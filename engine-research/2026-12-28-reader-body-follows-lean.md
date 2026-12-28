# The drawn body follows the lean (question I, DRK-095)

Static reading, the game was not launched. Everything is `[inferred-static 2026-12-28]` (read in the generated code) unless a
line says otherwise. Model sums come from the skeleton in `j_e_noguns.xmd` in its resting pose `[verified-numerically 2026-12-28]`;
in play the knees are already a little bent, so they are close, not exact. Distances are world units, 39.37 a metre.

## Short answer

1. **Smallest place: our own hook on `sub_821BF988`, on entry**, before `Feed` and before the original. For the player's DRAWN copy
   add the lean (world units, the `by[3]` of `dklean::MoveCamera`) to row 3 (+48, +52, +56) of every composed matrix of the skeleton
   instance in r5. Arms, gun, coat, shadow and spheres are all worked out after it, from those matrices. Nothing piles up, and the
   camera is not moved twice.
2. **Feet that stay are possible with the game's own leg solver**, the same `sub_821EE4E0` as the arms, chains 5 (right) and 4
   (left). About 40 lines more. The plain version (feet sink into the floor) is a good first step and the second is built on it.
3. **The arms are not a part of their own.** The left arm and the coat's chest are one mesh piece. If the torso must go, do it on the
   shader's copy of the bones, as the snake heads are pushed (b068), not by hiding a piece.
4. First to go wrong: the lean of one sample on the view and of another on the body. Checks at the end.

Worth knowing: the resting eye joint is at height 54.3, the shoulders at 46.0. So the view should reach the collar at about
**20 cm down** already, not only at 50 `[verified-numerically]` for the sums, `[hypothesis]` for the picture.

## 1. The place

**Who draws him.** `sub_82165D20`, on the worker threads. It builds the body's matrix on its stack (r1+256), makes a new skeleton
instance with `sub_8228E4C0` (kept at CD+880, with the frame number at CD+884), then calls `sub_821D21C0`, which calls the pose
function `sub_821CED18`. When a flag allows it and CD+884 is still this frame, the drawer uses the finished instance again and does not
pose. Either way each instance passes our hook once, so a shift is laid on once.

**The array.** `*(SI+36)`: one 64-byte matrix a bone, rows are the axes, row 3 is the translation, row vectors, resting pose to world.
Count: u16 at SI+60 (the file has 293; take the number from SI+60).

**The order in `sub_821CED18`:** locals from the animation -> bone 0 from the body's matrix -> foot placing `sub_821BD498` -> compose
all -> `sub_821B8208` (keeps the body's matrix at IK+1328, its row 3 at IK+1376 = the place of joint 24) -> **`sub_821BF988`, the
hands** -> `sub_821B8300` if no hand was placed -> head again from bone 11, its parent the composed bone 10 -> bone 24 from bone 11.
Every step after our hook takes its parent from the composed matrices, so it follows.

**What to write**, in `REX_HOOK_RAW(sub_821BF988)`, inside the lock:

    NoteObject + UpdatePick                    // unchanged: the pick must see the shoulders where the game has them
    if (lean != 0 && drawn copy (IK word +0 & 0x00020000) && kPlayerVtable && this ik is the picked player)
        for b in 0 .. u16(SI+60)-1:  *(SI+36) + 64*b + 48/52/56  +=  by[0..2]
        IK+1376/1380/1384  +=  by[0..2]        // only the game's own hand step (sub_821B8300) reads it; rewritten at every pose
    Feed(...)                                  // after, so anything of ours that reads the bones sees the moved body
    __imp__sub_821BF988

Keep `by[3]` beside the view that `NoteView` keeps, one value for both eyes, and take it from there.

**The camera is not affected.** Its pose (`sub_821DD7F8`) takes a road in `sub_821CED18` that skips feet and hands, so it never
reaches this hook. That fits the 2.000 feeds a head sample you measured.

**Who reads the matrices afterwards:**

| Reader | What happens |
| --- | --- |
| Arm solve, fingers, `dklimbs`, `BodyStep`, `NoteBody` | start from the moved shoulders; the targets stay on the controllers |
| Held guns, laser (`sub_821D4BC8`, `sub_82164A88`) | hang on the hand bones, so they stay with the controllers |
| Coat and hair cloth (`sub_821D21C0`, after the pose) | worked out from the moved bones, see below |
| Mesh draw `sub_825C4C50`, and `sub_825DB030` beside it | both read `*(SI+36)` by address: same moved bones. That the second one is the shadow is a `[hypothesis]` |
| Water mirror | drawn from the same scene queue (dossier), so it should show the moved body `[hypothesis]` |
| `sub_821816C8` (the place of the head joint, bone 11) | uses the drawn pose when it is this frame's, so it moves along; what asks for it was not found |
| The 30-a-second copy, the camera | have instances of their own: untouched |

**The cloth is safe.** It keeps the pelvis matrix of the last pass and starts afresh by itself when the pelvis moved more than 16 units
beyond its known speed (64 while CD+10346 is not 0), turned more than 60 degrees, or 0.2 s went by. A head never leans that fast; a
switch thrown or `lean.reset` does, and then the coat simply restarts. It is also given a height of the character's z + 1.6 (5.75 less
when crouched); that this is the floor the tails rest on is a `[hypothesis]`.

**A gain to expect.** At 50 cm down the controllers are about 25 units from the unmoved shoulders and the arm is 17.2 long (8.80 +
8.40), so today the drawn hands should stop short of them. Moving the body ends that `[verified-numerically]` for the sums.

## 2. The feet

**The game does solve the legs after the animation**, inside `sub_821BD498`, before the hands. It already does the very thing asked
for: it lowers the whole body (IK+1632, at most 15 units) and puts the feet back. Its call:

    IK+40 (byte) = 5 right leg (bones 2, 3, 4)  or  4 left leg (5, 6, 7)
    sub_821EE4E0(r3 = IK+32, r4 = skel, r5 = SI, r6 = 64-byte target, r7 = world, r8 = CD, r9 = 0, r10 = 0)
    target: rows 0-2 = the foot bone's world rows, +48 = the foot JOINT's world place

At its end the solver composes the leg and what hangs on it (toes 68, 69) again. Lengths: thigh 12.85, shin 12.54, together 25.39;
hip to ankle at rest 25.37.

**Second step:**
1. Before the shift keep the rows of W(4) and W(7) and the joints' places P(4)*W(4), P(7)*W(7).
2. Shift everything by the whole lean.
3. Lean down: solve chains 5 and 4 with the kept rows and the kept place **plus the lean's flat part only**. The feet slide along the
   floor under him and keep their height. A foot held still on the floor would be out of reach at once: the legs are almost straight.
4. Lean up: skip the solve; the feet rise a little.
5. Call `__imp__sub_821EE4E0` directly, not through our hook, and put IK+40 back afterwards. At the entry of `sub_821BF988` r6 is the
   world and r7 the CD; the solver wants them as **r7 = world, r8 = CD** (the hands' own calls pass them on that way). It needs 64 free
   bytes on the guest stack for the target, and all of the hook's own registers kept, since it is called before the original.

**How deep:**

| Down | Hip height | Knee opened to |
| --- | --- | --- |
| 10 cm | 25.1 | 115 degrees |
| 20 cm | 21.2 | 87 |
| 30 cm | 17.2 | 64 |
| 40 cm | 13.3 | 44 |
| 50 cm | 9.3 | 26 |
| 60 cm | 5.4 | 8 |

Past 40 cm thigh and shin are folded into each other. Suggested: bend for at most 15 units (38 cm, the game's own limit) and let the
feet sink for the rest. Which way the knee points comes from a hint inside the solver; I did not follow where the leg's hint is from.

**Moving only the pelvis or the lowest spine bone** and leaving the legs untouched would tear the mesh at the hips: the coat piece is
weighted to pelvis, spine and both thighs. So it is all bones plus the leg solve, not one bone.

**First step or not:** take the plain version first. It ends the dark view and corrects the arms by itself, and the floor hides the
sunk part `[hypothesis]`. It looks wrong on open stairs, grates and in the water's mirror. Leg solve second, behind its own switch.

## 3. Leaving the torso out

Jackie's model has 20 pieces at full detail. The first 11, read from the file `[verified-numerically]`; the other 9 carry no bone list
in the record I could decode and were not read further:

| Piece | Triangles | What it covers |
| --- | --- | --- |
| 0 | 2235 | **left arm, hand and fingers, both upper arms, chest, spine, pelvis, thighs, top of the coat** |
| 1 | 430 | legs, feet, coat |
| 2 | 1086 | right forearm, hand and fingers, coat tails |
| 3, 4 | 107, 94 | coat tails |
| 5, 6 | 1474, 200 | face, eyes |
| 7, 8 | 1792, 328 | hair |
| 9 | 884 | the hood and shirt: chest, spine, pelvis |
| 10 | 240 | something on head and chest |

The game asks `sub_825C37B0` for every piece (0 = leave out), with masks in the draw's animation state at +48 and +50. Hiding 1 and 3 to 10
would be easy, but piece 0 keeps the chest and the left arm together, so the view would still be inside the coat.

**If it is ever needed:** in the hook on the palette writer `sub_8224AB18` that already pushes the snake heads, for palettes whose table is
the player's `*(SI+36)`, shrink the torso bones (1, 8, 9, 15, 10, 11, coat 100-219, hair 220-292, thighs) to one point past a set lean.
Only the shader's numbers change: cloth, hands and shadow table stay whole. Triangles between the chest and the sleeves will stretch to
that point; how that looks is a `[hypothesis]`. Do not write it into `*(SI+36)`: the cloth would restart every frame.

The cheap stopgap needs no code: `lean.max_down` at about 0.15 m keeps the view above the shoulders.

## 4. What goes wrong first, and the checks

Likely faults, the likeliest first:
1. **Two samples mixed**: view leaned by one head sample, body by the one before. While moving, chest and shoulders swim against the view;
   the hands do not. Cure: one kept `by[3]`.
2. **The pick**: a shift before `UpdatePick` makes his own shoulders look 20 units off, and `OwnView` may refuse him. Keep the order.
3. **The 30-a-second copy keeps its old shoulders.** Deep down its arms cannot reach, so its gun is not where the drawn one is. Anything
   the game takes from that copy (flash, shells, tracer start) could appear away from the gun `[hypothesis]`. It would be so today as well.
4. **Hands not fed** (talk views, guns away): the shift must still run, or the body jumps. That is why the test is on the player's drawn
   copy, not on `fed`.
5. **Scripted moves with a partner** (CD+10302 not 0) never reach this hook: no body lean there, as now.
6. **Body dropped from the picture at a far lean**: the queue entry keeps the unmoved body matrix. The model's radius is 57.7 units
   (1.47 m), far more than a lean, so unlikely.

Checks, cheapest first. Build with `lean.body` 0/1, a fixed test shift (`lean.body_test` x, y, z in units) and a count of shifted poses.

| # | Do | Right | Wrong means |
| --- | --- | --- | --- |
| 1 | Read u16 at SI+60 and the shift count | about 293; same rate as the drawn hand calls | 0: wrong instance or bit |
| 2 | Head still, test shift 10 units down, picture pair | body and coat 10 lower, hands and guns unmoved, view unmoved | view moves too: the camera does pass the hook. Hands move: the shift ran after the solve |
| 3 | Same shift for 60 s, read W(1)'s height a few times | constant | sinking: an instance passes twice |
| 4 | Lean 50 cm down, switch 0 then 1 | dark, then clear; hand-to-controller distance falls to about 0 | still dark: another copy is drawn |
| 5 | Lean 10 aside, 20 forward, 40 down with a gun; shoot | gun on the controller, shots as on b129, flash at the muzzle | flash off: fault 3 |
| 6 | Slow and quick swaying while looking down | chest still under the view | swims: fault 1 |
| 7 | Look down, shadow on a wall, water, stairs | feet in the floor (plain) or on it (leg solve); shadow ducks along | |
| 8 | Talk view, snake view, scripted move, level load, `lean.reset` | no jump of the body, coat restarts at most once | fault 4 or 5 |

## Not read

What calls `sub_821816C8`; where the leg's knee hint comes from; the flag that lets the drawer use the pose again; whether the player's
own head pieces are hidden in first person, and by what; the nine other mesh pieces.
