# What is left for the whole of Enhanced VR Presence on The Darkness's port: the plan (DRK-039)

2026-12-28, Build PC, Fable, /pd. **A plan, with two builds made the same day and not run (b117, b118). The game was not
launched.** Tefa, 2026-12-28: *"please work on bringing full functionality of EVP to the darkness"*.

## 1. Where the port stands against the app's ten tabs

| Tab | The port | Proven |
| --- | --- | --- |
| Game | answers | `[verified-live 2026-12-11, simulator]` |
| Grip zones, with Moves | answers | `[verified-live 2026-12-22 / 12-23, simulator]`; the real app on it: Tefa's row |
| Hand poses | answers | `[verified-live 2026-12-11, simulator]` |
| Weapon | answers | `[verified-live 2026-12-11, simulator]` |
| Holsters | answers | `[verified-live 2026-12-11, simulator]` |
| Collision | answers (switches and sizes) | `[verified-live 2026-12-11, simulator]`; the finger collision itself never worn |
| Freeze | answers (Hand Freeze's layer loads) | `[verified-live 2026-12-11, simulator]` |
| **Spheres** | **hand spheres: built as b117**; the gun's and the body's: not built; none drawn in the picture | `[compile-verified 2026-12-28]`, `[verified-numerically 2026-12-28, 38 checks]` |
| **Body** | **widths and hand size: built as b118**; lengths and the shoulder: not built | `[compile-verified 2026-12-28]`, `[verified-numerically 2026-12-28, 21 checks]` |
| **Timings** | nothing | section 4 |

## 2. What was built today, and the two runs it needs first

- **b117, hand spheres** (`vr_spheres_logic.*`, `vr_spheres.cpp`; build 1 of `2026-12-25-spheres-tab-plan.md`). The axis
  question of that plan's section 2 is answered from Village's own measurement (visceral-re8-vr modding-notes
  `2026-11-08-slider-directions-measured.md`: "+X twists, +Y swings sideways, +Z bends"): x runs along the bone, z is the
  bending line `[measured there 2026-11-08, n=1 pose per hand]`. The port builds that frame from the hand's shape. Which end
  of each axis is "+" is NOT known: `spheres.l_x .. r_z`, first guess +1.
  Run: `dk_spheres.py <build> put`, `check`, then the fingers with and without the ball (`dk_fingers.py glide`), `clear`.
- **b118 = b117 + the body's widths and hand size** (`vr_body_logic.*`, `vr_body.cpp`, namespace `dklimbs`, values
  `limbs.*`). Written after the game's hand placement; each limb composed again from its first bone.
  Run: `dk_limbs.py <build> put`, `check`. **Its first PASS line to look at is THE PROOF**: `limbs.left_hand` equal to
  `limbs.want_left_hand`. Three things this run settles, none of them known today:
  1. whether the game's composer (`sub_82420678`) takes a local 3x3 that is no pure turn `[hypothesis: it is plain
     matrix sums; not read]`. If the hand reads 1.00 with 1.25 asked, it does not, and the route moves to the composed
     matrices themselves (scale each bone's composed rows about its composed pivot, after the last compose);
  2. whether the skin between two bones looks right (the elbow and the wrist are blended between bones);
  3. whether the legs drawn in the headset are this skeleton instance's (the drawn body is a second copy of the player,
     DRK-004): if `limbs.active` counts the legs and a thigh does not change in the picture, the second copy needs the same
     call.
  Which leg is the file's left one is a guess (`limbs.swap_legs`).

Neither build changes anything with no file in the link's folder `[inferred-static]`: b118 is safe to run for other work.

## 3. The body's LENGTHS and the SHOULDER (build 2 of the body)

**Why it is not in build 1:** a length changes where the next joint is. The hand is put on the controller by the game's
own two-bone solve (`sub_821EE4E0`, called from `sub_821BF988`; reader's notes in `dev-archive/recon/2026-10-28-hand-ik-sim/`).
A length written after the solve moves the hand off the controller; the solve has to work with the new length.

**To read first, no game needed (MODEL: FABLE):** in `sub_821EE4E0` (generated code), where the two bone lengths come
from. Three candidates, each with its own route:

| The solve takes its lengths from | Then a length is |
| --- | --- |
| the bind pivots in the skeleton's node records (`*(skel+12)` + 16 + 48 x bone) | the pivots of the child and everything below moved along the bone, once, the old ones kept to put back; plus the same shift added to the child's local row 3 every frame so the skin follows. Shared by every instance of that skeleton: check that only Jackie uses it |
| the composed matrices of this frame (`*(SI+36)`) | a shift in the child's local row 3 written BEFORE the solve (at `sub_821BF988`'s entry, where `vr_hand_ik.cpp` already writes the targets) and a compose of the arm there |
| numbers kept in the IK object (`IK+32` on) | those numbers, scaled |

Also to read: whether the composer uses a local's row 3 at all (`vr_hand_poser_link.cpp`'s header: "the pivot's .w
decides whether the local translation counts" `[hypothesis]`).
**The shoulder** (Village: the upper arm's own place on the collar) is the same question one bone up: collar 12 / 17 to
upper arm 13 / 18.
**Its proof in the run:** with a length set, the hand's grip point still lands on the controller: the distance between the
target written and the grip bone's composed place, logged before and after (the solve's own error stays what it was).

## 4. Timings: FIRE held on a frame, PLAY SLOW, the recoil kick

What the app does (enhanced-vr-presence `TabFire.cs`, `TabKick.cs`; Village's `fireclip.h`, `kick.h`): `evp.json` says
`fire` + `fire_seq` (armed for the next shot), `fire_frame` (the frame to hold), `fire_slow` (percent); the state says
`"fire":{"state": idle / armed / held / slow, "clip", "frames", "frame"}`; `kick.json` holds keys `[frame, back cm, up cm,
muzzle degrees]` per gun.

**The Darkness is easier than Village in one way:** in the port the gun's place in the hand is OURS (the controller's pose
plus the Weapon tab's aim, `vr_gun_aim.cpp`; drawn by `vr_gun_model.cpp`) and the slide's travel is ours too
(`vr_gun_parts.cpp`). So "the shot's frames" need not be a clip of the game's:

1. **A shot clock of our own.** The fire hook is known (`sub_82325CA8`, `vr_shot_aim.cpp`). A shot starts the clock;
   frames = the clock at 60 a second up to a length per gun (first guess 20 frames; the state's `frames`).
2. **The kick** = `kick.json`'s keys read on that clock and laid on the gun's place and turn in `vr_gun_aim.cpp`, where
   the aim is laid on (so the hand, the dock, the left hand and the shot's line all ride it, as the aim does).
   **Decided (Tefa 2026-12-28: "only the gun as in village"):** the kick moves only the gun shown; the shot's line is not moved.
3. **FIRE held** = the clock stopped on `fire_frame` after an armed shot; the gun stands kicked at that frame, the slide at
   its travel for that frame, until LET GO. No game call needed.
4. **The game's own part of a shot** (the muzzle flash, the game's own hand animation if any is still drawn) runs on the
   game's time. `sub_821D3DA0`'s last argument is the held item's animation time `[inferred-static, dossier 6p]`: to
   read whether writing it holds the gun's own animation, and what the flash's clock is (DRK-080 looks at the flash's
   makers already: do both in one read).
5. **PLAY SLOW** needs the whole game slowed: a time scale. Not known in this engine `[not looked for]`: look for the
   frame time the character update uses (`IK+1496` is a frame time `[inferred-static 2026-10-28]`; its source is the
   place to start) or a console variable. If none is found cheaply, PLAY SLOW stays off and the app's button says so.

Order: 1 + 2 + 3 as one build (no reading needed beyond the two files named; MODEL: OPUS), with number tests for the
clock and the keys and a run script; then the read for 4 and 5 (MODEL: FABLE).

## 5. The rest of the spheres

- **Builds 2 and 3 of the spheres plan** (the gun's shapes on its moving parts; the body's and the world's): as planned
  on 2026-12-25, after b117's run. Build 3's question "has Jackie body bones" is answered: yes, the whole body
  (ENGINE-DOSSIER, the skeleton table: pelvis 1, legs 2-4 / 5-7, spine 8 / 9, chest 15, neck 10, head 11, collars 12 / 17,
  upper arms 13 / 18) `[measured from the file]`; whether they move with the body drawn in the headset is b118's run,
  point 3 above.
- **The spheres in the picture** (seen over the hands in the headset): still the open route of 2026-12-11 (rings from
  Window View's headset layer, or the port's own quad layers). Nothing new today. It is the one piece of "full
  functionality" with no build path chosen: Tefa was asked on 2026-12-11 and on 2026-12-22 said the desktop app goes first.

## 6. Not established

- Everything in section 2's list of three.
- Section 3's table: which row is true.
- Whether a hand made bigger still closes on a gun's grip the way its poses were tuned (the poses are angles, so the
  fingers reach further): Tefa's look.
- The cost of four more composes a frame (two arms, two legs) when a file is there: not timed. With no file: none.
