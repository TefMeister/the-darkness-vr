# Leaning and ducking: the head's place put into the game (DRK-095), and the backward slide

Static read, 2026-12-28, asked by the live session. Nothing was run, built or changed. Everything tagged
`[inferred-static 2026-12-28]` was read in the port's source (`dev-archive/port-project/src`, commit 62ac540 plus the
working copy) or in the recompiled game code; `[measured, kept log]` was counted in kept logs; `[hypothesis]` is a guess.

## The short answer

1. **One addition in one place does it.** In the camera hook (`sub_823F9B00`, vr_probe_frame.inc) add the lean to the
   camera's place (+48) **before `dkxr::NoteView`**. `LastView` is then the leaned camera, `HandSample.head_p` stays the
   real head, and since every map in the port is `LastView place + (x - head_p)`, the hands, spheres, shapes and touch
   come out right with no change: gamecam + (hand - anchor) is the same number as leanedcam + (hand - head).
2. **Three users need the camera WITHOUT the lean**, so keep a second copy (`LastGameView`): the player's shot test
   (`shot.near`, 8 units), the player pick (`UpdatePick` / `OwnView`) and the body's turn and step (`dkbody::Frame`,
   which already gets it).
3. ⚠️ **The shot test is the trap.** A shot counts as the player's when it starts within 8 units (20 cm) of `LastView`.
   Today that distance is 0.0 in 38 of 40 logged shots and 0.3 at most `[measured, kept logs]`. With a lean over 20 cm no
   shot of the player's would be re-aimed, silently.
4. **The slide:** it falls exactly on the port's own room step (`body.step`). One switch proves it: `body.step` = 0 and
   the same head move. For the first leaning build the step has to be off anyway.

## 1. Every place that turns room into world or back

| Place | What it does | With the lean |
| --- | --- | --- |
| vr_xr_head `TurnCamera`, `RotFor` | turns the rows, no place | no change; the lean is worked out from the same pair's sample |
| vr_xr_head `NoteView` / `LastView` | the copy everybody maps with | **becomes the leaned camera**; add `LastGameView` = the copy before the lean |
| vr_xr_head `SampleHands`, `HandSample.head_p` | the real head in the room | no change (must stay the real head, not the anchor) |
| vr_xr_head `FlyView` | picture only, after `NoteView`, from `eye_p` minus `g_fly_p0` | no change, but the lean must use the place the game keeps (`p` after the fly swap, so `g_fly_p0` while flying), or the fly walk counts twice |
| the eye shift, `dkbg::Camera` | after the lean, along the right row | no change; BeG0nE's camera lines will now hold the head's own movement |
| vr_hand_ik `ControllerPoint`, `Feed`, the rotation hook | hand = rows place + (grip - head_p) | leaned, no change |
| vr_hand_ik `UpdatePick` / `OwnView` | Jackie's shoulders against the camera: flat 45 at most, drop 20 at least (normal 28 to 41) | **unleaned**: a 30 cm duck is 12 units and can take the drop under 20, and the hands are refused |
| vr_shot_aim 201-206 `players` | shot start against `LastView`, 8 units | **unleaned** (the shot starts at the game's own camera) |
| vr_shot_aim, muzzle and direction | the drawn gun's muzzle, the controller's axes | no change: the shot leaves the leaned gun |
| vr_body_touch `Touch` | head ball and chest capsule hang from the rows' place | leaned, no change (follows the real head) |
| vr_spheres `InRoom`, `WorldToRoom`, `RoomToWorld`, `RoomFrame` | rows and head_p together | leaned, no change |
| vr_solids `Place`, `NoteBody` | world shapes by `RoomToWorld`; joints kept as (place - eye), hung back on the eye | leaned, no change. A joint kept from one sample and hung on the next is off by one sample's head movement (millimetres) |
| vr_heads 264 | the snakes look at `LastView`'s place | leaned, no change (they look at the real head) |
| vr_holsters, vr_holster_logic, `SpotsRoom` | all in the room, about head_p | no change |
| vr_evp_link `WriteState` | cam_w and hmd_room both = head_p | no change |
| vr_wheels, vr_wheel_logic `PlaceWheel` | placed in the room from head_p | no change (how the SDK shows it was not read) |
| vr_hud_draws, vr_hud_anchor | headings only, no place | no change |
| vr_body_turn `Frame` | the game's camera, called before `TurnCamera` | unleaned, already so. **Never hand it the leaned one**: the anchor would chase the head |
| vr_body_turn `NoteRawHead` and the anchor | the room place Jackie stands on | the anchor to share, section 3 |
| vr_body_turn `HeadOff`, `g_view_shown`; vr_bridge `HeadYaw` | directions only | no change |
| zones, two hands, one gun, holds | get world points already made | no change (no `LastView` or `head_p` in them) |

All rows `[inferred-static 2026-12-28]`, from a search of every use of `LastView`, `LastHands` and `head_p`.

The headset layer is drawn with the pair's own head sample, place included. Today that place is not in the picture; with
the lean it is, so the two agree better than now `[hypothesis]`.

**Jackie's own body does not lean.** Its drawing takes the game's own camera offset, not this buffer
`[inferred-static 2026-12-28]`. So the shoulders stay put: leaning 25 cm away costs 25 cm of arm, and leaning forward and
looking down can show the inside of the chest. Look at it in the first run; moving the torso is a later build.

## 2. What the game itself takes from the camera

| In the game | Takes | Does the shift reach it |
| --- | --- | --- |
| the draw, the viewport, the in-sight test `sub_826404B8` | this buffer | yes, as the eye shift does today `[inferred-static 2026-12-28]` |
| the client's kept camera, client+2032 | `sub_8249B238` copies the hook's result there | yes `[inferred-static 2026-12-28]` |
| the object at client+784: gets the kept camera (+224) and a speed (+228) every frame, with 1/32 as a scale (+220) | the kept camera | yes. By its shape this is the sound listener `[hypothesis]` |
| readers of client+2032: `sub_82494260` (distances to a point), `sub_823FAD28`, `sub_82499FF8` | the kept camera | yes; what the first two are for was not read |
| use, pick-up, the shot's start: `sub_82181A00` | `sub_821DC078`, the character's own camera | **no** `[inferred-static 2026-12-28]` |
| the look in `sub_82182388` (called by the input function `sub_8211C540`, has a line trace) | `sub_821DD7F8`, the character's own camera | **no**; that this is the use / pick-up look is `[hypothesis]` |
| aim assist `sub_82197790` | the character's CD+5760 / +5712 | no; who writes those two was looked for and not found |
| the talk view and the snake ride | `sub_821DC6F8`, then this same buffer | the lean would be added on top: leave it off there |
| other people seeing Jackie | not read | `[hypothesis]` his place, so ducking does not hide him |

So reach and use stay where Jackie stands: leaning toward a thing does not lengthen the reach.

⚠️ **A side effect to rule out: the listener's speed.** `sub_8249B238` works the speed out as (the hook's result minus
client+2032) divided by the frame's time (client+3216). `sub_82499C88`, called inside the hooked function, has by then
written the newest tick's UNSHIFTED camera to client+2032. So anything the hook adds reads as a speed: today the eye shift, with a
30 cm lean about 12 units a frame, 700 a second at 60 `[inferred-static 2026-12-28, arithmetic]`. If the sound uses it,
sounds would change pitch while leaning `[hypothesis]`. The cure is to add the same lean to client+2032+48 in the hook
(client = r3 on entry). Then the speed is as before.

## 3. The anchor's rule

**Set when the level starts and on recentre; after that it moves only with the ground Jackie really covers in a room
step. Never slowly following:** a follower melts a held lean or duck away under the player.

- Sideways and forward: the step's own anchor (vr_body_turn_logic `anchor_`, room x and z, the neck).
- Height: new, the head's height at the first level frame, changed only by recentre.
- The lean, in the body's own axes (turned by `RoomTurn(turned)`, as `TurnPose` does with the hands):
  lean = turned(neck - anchor) + neck_m x (head's flat forward - body's forward), and up = head height - anchor height.
  The second part is the 9 cm arc the eyes make when only the head turns; without it a turned head reads as a lean.
- Laid on the LEVEL rows as they are **before** `TurnCamera`: place += 39.37 x (right x dx + up x dy + forward x df),
  up = minus the down row; dx changes sign when `mirror` is set, as in `FlyView`.
- One value per pair, kept in the `PairHead` slot beside `rot`, so both eyes use the same.

**Limits (a start, to be tuned) `[hypothesis]`:** 30 cm sideways, forward and back together, 15 cm up, 60 cm down,
easing into the limit over the last 5 cm. Past the limit the picture stops and the hands stay right against the head.
**A limit alone is no promise against walls.** The width of Jackie's collision was not found in the notes or read in the
code. One reading settles it: walk him into a flat wall and take the camera's distance to it; the sideways limit is that
distance minus 5 cm (the near plane is 1.80 units, 4.6 cm). The game guards its own camera with a line trace that runs 12
units past the place (`sub_824329D0`, called near the end of `sub_821DD7F8`); the same trace could guard the lean later,
if it may be called from the thread the camera is built on (not checked).

## 4. The smallest first build

1. `lean.on` (0 as default), `lean.max_side`, `lean.max_up`, `lean.max_down`, `lean.reset`; readouts `lean.x`, `.y`, `.z` in cm.
2. Its own anchor (x, height, z), set at the first level frame and by `lean.reset`. **While `lean.on` = 1 the room step is
   off**, so nothing else moves the camera.
3. In the hook: `dkbody::Frame` as now, level rows, take the lean for this pair, `TurnCamera`, `NoteGameView` (unleaned),
   add the lean to +48 and to client+2032+48, `NoteView`, `FlyView`, the eye shift.
4. `UpdatePick` and the shot test read `LastGameView`.
5. Only while `InLevelNow()`; off during the snake ride.

**The proof, today's own test:** a ball fixed in the world, the head 10 cm right. Today its room place moves 10.4 cm; it
must now stay within 0.5 cm. Then 10 cm down, the same. Then a shot at 25 cm of lean: `shot.set` must go up by one (this
is the 8-unit trap). Then the hands at 30 cm down: `ik` still feeds.

**Second build:** the step back on, sharing the anchor, with `body.free` raised to the lean's limit. At today's 12 cm,
leaning past a corner walks Jackie out of cover. The two faults below come first, or the picture jumps: the give-up must
ease the anchor over instead of jumping, and ground covered after a step ends must be counted.

## 5. The backward slide

**Where: the room step** (vr_body_turn_logic part 3, the stick pushed in vr_bridge.cpp `dkbody::Pad`).
`[measured, kept log, n=1 run]`, the run shelved 2026-12-28_16-36-26, places from its [IK] lines about 23 s apart:

| Between | Camera moved, forward / right | Steps in between |
| --- | --- | --- |
| 16:31:07 and 16:32:18 (4 lines) | 0 / 0 cm | none |
| 16:33:05 and 16:33:27 | **-24** / +6 cm | 2 |
| 16:33:50 and 16:34:13 | **-21** / 0 cm | 2 |
| 16:34:13 and 16:35:25 (4 lines) | about 0 / -5 cm | none |
| 16:35:25 and 16:35:49 | **-17** / -5 cm | 2 |
| 16:35:49 and 16:36:12 | **-81** / -6 cm | 4, together 3.1 s of pushing, from 16:35:55.5 to 16:36:03.8 |

The last row is the slide reported: about 80 cm, over 8 to 10 s, then rest.

| Suspect | Verdict |
| --- | --- |
| the head's offset read as a step | **yes, by the timing above**; not yet proven by switching it off |
| vr_body_touch | no: it only moves the hands' points `[inferred-static 2026-12-28]` |
| the body's collision, a push from another character | nothing in the log speaks for it, and it would have to act only during steps `[hypothesis]` |

**Why backwards is not settled.** Three faults found in the code:

1. **The push is not turned by the gun's yaw.** The player's own stick is (`yaw -= g_aim_right_sign * g_aim_off_yaw`,
   vr_bridge.cpp 488 and 521), because the game walks along the gun's heading. The step's `blx`, `bly` (504-509, 538-543)
   go out unturned, so with the gun off the body's heading Jackie steps the wrong way `[inferred-static 2026-12-28]`.
2. **Ground covered after the step ends is not counted** (`if (stepping_ && moved_ok)`), so the glide to a halt is lost
   from the anchor `[inferred-static 2026-12-28]`.
3. **The place counted is the camera's, not the feet's**, so any sway of the view during a step is booked as ground
   covered `[inferred-static 2026-12-28]`; that the view sways backward here is `[hypothesis]`.

Fault 1 alone should cancel between a step right and the step back, so it does not explain a constant loss by itself.
Also seen: over all kept runs 47 of 228 steps ended by giving up after about 1.5 s `[measured, kept logs]`; each of those
jumps the anchor to the neck.

**The cheapest checks, in order:** (a) `body.step` = 0, the same 25 cm head move: no slide proves the place. (b) Step on,
the gun pointing straight along the body: no slide means fault 1; still a slide means 2 or 3. (c) Read the camera's place
at a step's start, at its end and one second later: movement after the end is fault 2.

**The fixes, small:** turn `blx`, `bly` by minus the gun's yaw in both branches; keep counting for about half a second
after a step ends, while the player's own stick is at rest; ease the anchor on giving up.

## Not found, said plainly

Jackie's collision width; who writes CD+5760 / +5712; what the game's people use to see Jackie; whether the object at
client+784 is truly the sound listener; how the SDK shows the wheel.
