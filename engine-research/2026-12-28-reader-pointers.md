# The red dots and the darkling orders: what draws them, what they aim with, and one dot per gun (DRK-076)

Static read, 2026-12-28, asked by the live session. Nothing was run, built or changed. Everything below is
`[inferred-static 2026-12-28]` (read in the recompiled game code) unless a line says otherwise.
`[hypothesis]` = a guess. Units: 39.37 to the metre.

CD = a character's client data. "Row 0" of a matrix = its forward direction.

## The short answer

1. **The red dot is a sprite standing in the world, one per hand, drawn by `sub_82164A88`.** It already starts at the
   gun's muzzle. Only its direction is wrong: it runs from the muzzle to the game's target point, and that point lies
   where the BODY faces. That is why the dots float.
2. **The game has the right behaviour built in, behind a switch of its own:** with the byte CD+7238 set, the dot runs
   along the gun's own forward. No build is needed to see it.
3. **The darkling orders do not use the dot, the camera or the gun.** They trace 13 m along the body's forward.
4. **The build:** one hook on the game's line trace `sub_824329D0`, looking only at who called it. For the dot, hand it
   a new end point along the barrel. For the orders, hand it an end point toward the dot. No game data is written.
5. **Do not move the game's own aim.** The body turns after it (worn in b041 and b042), and the game's hand solve and aim
   assist read it.

## 1. What draws the dots

`sub_82164A88` is called only by the character drawer `sub_82165D20`, twice in a row: r3 = 0 for the right hand
(record A, CD+9760), r3 = 1 for the left (record B, CD+9872). It runs on the drawer's worker threads, once per hand for
each picture drawn `[threads: from kept logs of the drawer]`. So the game can draw two for the player.

| Step | What it does |
| --- | --- |
| The gun's place | `sub_821D4BC8` (return address 0x82164BB0) with the DRAWN skeleton. Your hand target, the Weapon tab's aim and the kick sit on the hand's bone, so they are all in it. |
| Start | attach point 1 of the gun model, its muzzle |
| Direction, right | from the muzzle toward the target point (CD+5796, or CD+5820); in two special states the body's forward |
| Direction, left | from the muzzle toward the target point |
| Direction, CD+7238 set | row 0 of the gun's drawn matrix, both hands |
| Length | 2048 units (52 m) |
| Trace | `sub_824329D0`, **return address 0x82165018**: r4 = start, r5 = end, r6 = 0, r7 = 38, r8 = 11, r9 = result, r10 = the player's own number |
| Picture | "Sprite:laserdot", 1 unit back from the hit, added with a world matrix: its true depth in both eyes |

This corrects note 2026-11-29c, which says the question from 0x82164BB0 "draws nothing": it is the dot's.

**No dot is drawn when:** the hand holds nothing; that hand's magazine AND the reserve are 0; the hand is in state 7
with its flag set; the Creeping Dark is out (the drawer's own gate); or the hit is too near.

**Too near:** the size grows with the distance to the camera, and under a limit nothing is drawn. Not zoomed in, my
arithmetic gives **about 71 units, 1.8 m**. So standing close to a wall there is no dot, by the game's own rule.

**The left dot is already gone** with `gun.one` 1: your hook answers "nothing held" for record B there too. A real second
gun (DRK-065) must be let through at 0x82164BB0 as well as at the drawer's two addresses.

**The target point** is made by `sub_821BFCF0`: a 2048-unit trace from CD+5760 along CD+5712. This also answers an old
open question, who writes those two: `sub_821B8208`, called from the pose function `sub_821CED18`. CD+5712 is a copy of the
BODY's matrix and CD+5760 is the head bone's place. The old search missed it because the block is addressed from its own
start, CD+4384.

**Not the dot:** CXR_Model_LaserBeam, the template key NOLASER, the item flag `playerlaserbeam`. The dot reads none of them.

## 2. What the orders and the rest aim with

All of these start from the character's own matrix (character+80), which carries the game's yaw (CD+1048) and pitch
(CD+1044): the player's tick `sub_8211EAE0` rebuilds it from those angles. Our port holds the game's pitch level, so
**in VR an order always goes level, straight ahead of the body**: never at the floor and never up a wall.

| What | Function | Start | Direction | Trace's return address |
| --- | --- | --- | --- | --- |
| **Darkling order** | `sub_821CB398` | place + 54 up | body forward, 512 units (13 m) | 0x821CCD70, second one 0x821CCEEC |
| Demon arm | `sub_82182388` case 2 | place + 54 | body forward, 128 units | 0x821833D4 |
| Black hole | `sub_82184148` | place + 54 | body forward, 512 units | 0x8218425C |
| Creeping Dark's start | `sub_82182388` case 1 | the character | body, then the character's camera | none read |
| Use / pick up | `sub_8218CE50` | place + eye height | body; everything within 40 units is looked at | seven, not read one by one |
| Aim assist | `sub_82197790` | head bone | body (CD+5712) | 0x82197F1C, 0x82197F44 |
| The shots | `sub_82325770` | the gun's muzzle | the barrel, since shot.aim 2 | - |

**The order in detail.** On a fresh press of button bit 0x20 the trace's hit place goes out as message 26126 to every
darkling (receiver `sub_82595CE0`). It is the only sender. A second press within 0.5 s sends "no place", which is "come
back". With no hit, the end point itself is sent. If the first thing hit is an object of one certain class that accepts
message 593, a second trace starts 32 units past it.

**Thread:** `sub_821CB398` is reached only through function tables; that it runs on the game's tick thread is
`[hypothesis]`. Keep what the dot hands to the orders in atomics.

## 3. The smallest build

One new file, for example `vr_pointers.cpp`. No hook of ours is on `sub_824329D0` today.

**The dot.** A small hook on `sub_82164A88` keeps r3 (the hand) for this thread. In the hook on `sub_824329D0`, when
`ctx.lr` is 0x82165018 and `dot.gun` is 1:

1. start = the three floats at r4; d = the floats at `ctx.r1`+144, +148, +152 (row 0 of the gun's drawn matrix).
2. Write start + 2048 x d into the three floats at r5. Call the original.
3. **When nothing was hit** (low byte of r3 is 0, or bit 0x40000000 at result+80 is clear), also set `ctx.r30`, `ctx.r29`,
   `ctx.r28` to the bits of the new end's x, y, z. The game takes the end point from those registers, not from memory.
4. Keep per hand, in atomics: muzzle, d, hit place, time.

That is the game's own CD+7238 branch without its side effects: the switch would also show a dot on an empty gun and during
the Creeping Dark.

**The orders.** One rule for all three: **from the game's own start toward the dot's hit place.** At 0x821CCD70, 0x821833D4 and
0x8218425C, change only the end: end = start + reach x unit(hit - start), with the game's reach (512, 128, 512). At
0x821CCEEC also move the start to: first hit + 32 x that direction.

- Why not start at the muzzle: a gun pushed through a wall would order the darklings to the other side.
- After these traces the code reads its end point back from memory, so writing r5's floats is enough here.
- Kept line older than 250 ms (an empty hand, or no rounds at all): use the controller, whose place and direction
  `dkshot::NoteHand` already receives: toward place + 512 x direction. Without that too, leave the game's own.
- A switch each: `point.orders`, `point.arm`, `point.hole`. Build the orders first.

**Two differences between dot and order to know about.** The dot shows up to 52 m, an order reaches 13 m: past that it goes to a
point in the air on the way. And the two traces stop at different kinds of things (dot 0 / 38 / 11, order 32 / 3 / 3), so
on glass, railings or people they can differ `[hypothesis]`.

**The kick.** The dot rides the drawn gun, so it jumps with the recoil, while the shot's line has the kick taken out. If
Tefa wants a still dot: run `dkkick::ShotLine` over the start and d in step 1, behind a switch.

### If the game's own aim were moved instead

| Written | What goes wrong |
| --- | --- |
| CD+1032..1048 (view angles) | Jackie's body turns after the hand `[worn b041, b042]` |
| character+80 | the body and everything in the table of section 2 turns with it; the player's tick rebuilds it anyway |
| CD+5712 / +5760 | rewritten at every pose; the game's own hand solve and aim assist read them |
| CD+5796 (target point) | the same readers, and one point cannot serve two guns |

## 4. The checks, cheapest first

1. **No build:** start with DK_GWRITE=1. Read the word at CD+7236, set its third byte to 01, leave the other three. Do it for
   the CD the hand hook meets; that is the one the dot reads. Expected: the dot jumps onto the barrel's line and follows the
   hand. If it does, the reading of section 1 is right. Put the word back.
2. **Counters in the hook:** right hand once per picture drawn, left hand 0 with `gun.one` 1. Nothing in hand: 0.
3. **The line:** the angle between the kept d and the shot's barrel (`sub_822C3778`, row 0) under 0.5 degrees with the kick
   over. If it is a steady larger number, attach point 1 has a turn of its own: use the shot's row instead.
4. **It follows:** turn the pretend hand 30 degrees: d turns 30, and the body's yaw does not move.
5. **Picture pair**, a wall about 3 m away: one dot, and its shift between the eyes equal to the wall's at that spot.
6. **A shot at that wall:** the hit within the gun's spread of the dot.
7. **None when it should be none:** magazine and reserve at 0; a wall at 1 m (the near rule of section 1).
8. **An order with a darkling out**, body still, hand 30 degrees to the side and a little down: the place in message 26126
   within a few units of the dot's hit when that is under 512 units from the body. With `point.orders` 0: straight ahead of
   the body. Then the double press: "come back" must still work.
9. The demon arm and the black hole, last.

For Tefa afterwards: is the dot too big or too small, should it stay still in the recoil, and do the orders go where the
gun points.

## Not found, said plainly

- Who sends the message that sets CD+7238 (it is set in `sub_8214D938`).
- Which thread runs `sub_821CB398`.
- How "use" chooses between several things in reach, and the seven traces in it.
- What the sprite's size number does past the near limit (it is split into a whole part and a rest).
- The class of object that triggers the order's second trace, by name.
- Whether the attach point's turn differs from the gun's (check 3 settles it).
