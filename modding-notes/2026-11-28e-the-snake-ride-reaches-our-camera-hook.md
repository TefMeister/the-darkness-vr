# The Creeping Dark's ride reaches our camera hook; a switch holds it level on walls and ceilings (2026-11-28, `/pd`)

`[ID DRK-019]` Tefa's idea of 2026-11-28 (mod-ideas `games/the-darkness.md`, "The steerable snake watched from outside",
its smaller first step: keep the ride, hold the horizon level). Static reading only, Opus. **The game was not launched,
and nothing here has been run.** Every claim is `[inferred-static 2026-11-28]` unless tagged otherwise.

## What was asked

1. Where the game makes the camera while the snake is steered: which object it follows, where its matrix is built,
   whether the engine camera function `sub_821DC078` builds it.
2. Whether the roll can be taken out in our camera hook the way `ctl.flat_view` takes the game's pitch out in a level.
3. Whether the snake's own head and body are drawn during the ride (for the bigger idea, watching it from outside).

## 1. Where the snake's view is made

The snake power is two world objects (class registry in `.data`, `{0, name, create, parent}`):

| Class | record | create | object size | vtable | parent |
| --- | --- | --- | --- | --- | --- |
| `CWObject_CreepingDark` (the power, the steering) | 0x82A44008 | `sub_8269F9F0` | 800 | 0x82092628 (+ 0x82077FA4 at +664) | `CWObject` |
| `CWObject_CreepingDarkEntity` (a model) | 0x82A44078 | `sub_8269FA88` | 640 | 0x820926C8 | `CWObject_Model` |

The chain from our hook to the snake, read from the code:

1. Our camera hook wraps `sub_823F9B00`, the client's view build. It sends **message 32** ("give me your camera",
   64-byte matrix answer) to the player's object.
2. Message 32 lands in the character's client message handler `sub_821570E8` (jump table 0x82157158, index 30
   `[measured: the table read]`), which calls **`sub_821DC6F8`**, the character's camera. It is its only caller.
3. `sub_821DC6F8`, in order:
   - client data (CD) + 8300 set: message 569 to that object, its answer is the camera (scripted cameras), then
     return;
   - otherwise Jackie's own matrix (char + 80, blended with + 144 by the tick fraction), and then:
   - **CD + 7664 bit 0x200 set (a power is out) and the object in CD + 7676 exists:** `sub_82699568(that object,
     server, out = stack + 400, CD + 8316, server tick, f1 = tick fraction)`, **the snake's own camera**. If it
     answers 1:
     - from 5 ticks after the ride began (snake data + 116; + 120 and a flag at + 148 bit 0x02000000 for the way
       back) the snake's matrix is the camera, as it is;
     - before that (and on the way back) Jackie's ordinary camera `sub_821DC078` is built and the two are blended,
       rotation by quaternions (`sub_8212E9E0` in, `sub_8212E8F0` out), position by a straight blend,
       t = (ticks + fraction) * 0.2.
   - no snake: `sub_821DC078` as always.
4. Back in `sub_823F9B00` the usual axis turns and then our hook's own work run on the result.

So: **the camera follows the Creeping Dark object, its matrix is built by the snake's `sub_82699568`, and the engine
camera function `sub_821DC078` is used only for the 5-tick blend in and out.**

What `sub_82699568` builds: the snake data is `sub_82697E80(snake)`; its owner is the object number at data + 144.
The rotation is a **full quaternion** kept in the owner's client data at **+8336 and +8352**, blended by the tick
fraction and turned into a matrix (`sub_8212E8F0`). Nothing in it removes roll: on a wall or a ceiling the view turns
with the surface, which is what Tefa sees. A state byte at data + 345 = 3 or 4 takes a second path
(`sub_8269E3E8`, then message 32 to the object in CD + 9114) `[hypothesis: the going-out and coming-back states]`.
Who writes the two quaternions (the snake's surface following) was not read.

Side finds on the way, kept because they cost time to find:
- Message **4257** to a character sets the object its camera follows (CD + 10302 = msg + 12, a start time CD + 10308 =
  msg + 4, flags CD + 10300 = msg + 8); **4258** clears it. Both are sent only by `sub_82180D60`, which runs on message
  **4111**; 4111 is sent by the mounted turret `CWObject_Turret` (vtable 0x82093CB0, slot + 84 `sub_826D54C8`) and two
  other classes. That is the turret's camera, **not** the snake's.
- The darkness powers are started in `sub_82182388` (a 32-way switch on the power number), which also keeps CD + 7664.

## 2. Can the roll come out in our hook? Mostly it already does

The snake's matrix comes back through `sub_823F9B00` like any other view, and `ctl.flat_view` (on by default since port
b038) rebuilds the drawn rows level in a level (`dkview::InLevelNow`, true while view builds keep coming). So in
b038 and later the ride should already be held level for most of it `[inferred-static; not seen in the headset]`.
Two holes, both harmless for Jackie and both normal for the snake:

1. When the view points nearly straight up or down (forward's level part under 0.2, about 78 degrees: climbing a
   wall), the rebuild is skipped and the raw rolled view shows for those frames.
2. The rebuild keeps the side the down row is on, so on a ceiling the picture stays upside down.

And one interaction: `ctl.level` pushes the right stick up or down to bring "the game's pitch" back to level, and that
pitch is read from the drawn view. During the ride it would be the wall's slope, so the push would steer the snake
`[hypothesis: the snake is steered by the right stick]`.

### The switch: `ctl.snake_level` (DK_VR_SNAKE_LEVEL), default 0, in port b045

New `vr_snake_view.cpp`. A watch-only hook on `sub_82699568` notes when the snake's camera answered (fresh for
200 ms). With the switch on, while that holds and in a level:
- heading = forward's level part; past |forward height| 0.9 (about 64 degrees) down's level part times forward's
  height is blended in, which for a camera that only pitches is exactly the heading at every pitch, straight up and
  down included; shorter than 0.05: the last heading;
- down = world down on the side an ordinary level view has (learnt from the frames before the ride);
- right rebuilt with the handedness of the game's own basis (the stencil depends on it);
- the level push is held off.
Default 0 changes nothing. Readouts: `snake.views`, `snake.rides`, `snake.levelled`, `snake.held`, `snake.tilt`
(degrees the game's view was off upright: a wall about 90, a ceiling about 180), `snake.upright`; one `[SNAKE]` log
line when a ride starts and one when it ends.

`[compile-verified 2026-11-28]` (the whole port, linked). `[verified-numerically 2026-11-28]` on the shipped
`vr_snake_view.cpp` compiled into a harness with stub headers (`port-project/tests/snake_level/`): 24 poses (pitch
-90 to +90, ceilings, a 45-degree roll on a slope, a roll of 90, both handednesses) come out level, right side up,
square, the handedness kept and the heading right; the first version missed by 7 degrees at pitch 10 with roll 45 and
was changed to the blend above; a pitch sweep 0 to 90 at roll 0, 20, 60 never steps more than 0.8 degrees per 0.1
degree of pitch. Not run in the game.

**What would show the reading is wrong, not just a knob:** with the switch on, `snake.views` stays 0 during a ride
(the snake's camera is not `sub_82699568`), or `snake.tilt` reads near 0 on a wall (the roll is added after our hook,
not before).

## 3. Is the snake drawn during the ride?

Not established. What is known: the visible part is its own model object (`CWObject_CreepingDarkEntity`, a plain
`CWObject_Model` subclass whose spawn sets flags 9 at + 364), so there is a body in the world to look at from outside.
Whether its head shows in front of the ride camera, or the game hides it near the camera, was not read. One picture
from the simulator answers it: ride, then `ctl.flat_view` as is, and a screenshot; for "from outside", a camera moved
back along the view would show whether the body is drawn at all.

Hint for the bigger idea `[hypothesis]`: `sub_821DC6F8` already knows how to blend between Jackie's camera and the
snake's (5 ticks), so "Jackie's eyes while the snake moves" is a matter of choosing the other end of that blend, plus
steering that no longer matches what is seen.

## The one live test (DRK-019), simulator first

Port b045 (`build-test-b045`, saved build `snake view/v0.1.0-b046`). In a level, the Creeping Dark ridden up a wall
and across a ceiling, twice: `ctl.snake_level 0`, then `1` (the bridge's `set`). Read `snake.views` (above 0 = the
right function), `snake.tilt` (about 90 on the wall), `snake.levelled`, and one screenshot on the wall in each run.
Outcomes: switch 1 level on the wall and the ceiling = ready for Tefa to wear; `snake.views` 0 = wrong function, back
to `sub_821DC6F8`; level but the snake no longer steers on walls = the push was not the only thing, look at what the
right stick does to the snake.
