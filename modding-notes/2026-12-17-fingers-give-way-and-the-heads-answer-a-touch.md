# Fingers give way, and the Darkness heads answer a touch (2026-12-17, `/lm`, Fable, Build PC)

Tefa, 2026-12-17 about midday: *"can you work on getting the darkness collision working like you did with re8
yesterday, and get that collision with darkness snakes working, with the colour change on touch and looking at Jackie
and hissing when hit stronger"*. Three features: **DRK-043** finger collision like Village's, **DRK-044** a head
changes colour on a touch, **DRK-045** a head looks at Jackie and hisses on a harder hit. Tefa cannot wear the headset
for about ten hours: everything here is proven on the pretend headset, by numbers and pictures.

## The plan, written before the code (each feature's whole loop)

| | DRK-043 fingers | DRK-044 colour | DRK-045 look and hiss |
| --- | --- | --- | --- |
| What acts | the Hand Poser link's step after the game's hand placement (the one writer of finger joints) | the head's own draw | the head's bone numbers at the shader (the look); the game's own sound call (the hiss) |
| When | every frame: last frame's bend goes in, then the joints as drawn are measured for the next | while a hand is in a head, fading after | when a hand closes on a head faster than `heads.hard_speed` |
| Its limit | 50 degrees a finger, 12 the thumb; a share (0.35) of the overlap a frame | strength 0.6 on a touch, 1.0 on a hit; fades in 0.9 s | at most one hit per head every 2.5 s; the look lasts 1.8 s, at most 130 degrees |
| Switched off | `fingers.on` 0 / `DK_VR_FINGERS=0`; the Collision tab's "fingers give way" | `heads.react` 0 | `heads.react` 1 (colour only) or 0 |
| Dialled | `fingers.*`, `collide.finger*`, `collide.snake_*` (the Collision tab lists every `collide.*`) | `heads.touch_tint`, `hit_tint`, `tint_out` | `heads.hard_speed`, `rest`, `look_s`, `look_in`, `look_out`, `look_max` |

Every number is a first guess and a live value, as agreed: nothing is polished here.

### Which step runs last (DRK-043)

The game places the hands in `sub_821BF988` (our controller targets, the body touch's push and the dock are inside
it). The Hand Poser link's `AfterIk` runs right after it and is the last and only thing that writes a finger joint.
So the bend is turned into the finger joints there, before its re-compose (`dkfingers::Apply`), and the joints as
drawn are measured after it (`dkfingers::Measure`) for the next frame: one frame late, as in Village, never a second
writer. A frame the game draws twice without writing the joint again is recognised bit for bit, so a bend is never
added twice (`fingers.twice` counts them).

### What is carried from Village and what is new

- `fingermath.h` is Village's file, byte for byte (tubes with round ends, the vote of every overlapping shape weighed
  by depth, the bend as a share from the finger's own lever).
- New: in Village a finger met the other arm only. Here the list also holds the gun in the other hand (the body
  touch's line with its radius) and the two Darkness heads (ten neck pieces and the head to its snout, as drawn after
  their own push). `Vote()` in `vr_fingers_logic.cpp` is `turn_of()` over that list; the test checks they give the
  same numbers.
- The bend is a turn about a fixed line of the body's own bind axes: forward (X) for the four fingers (the Hand Poser
  run of 2026-11-15: "the curl is about X"), and a line of its own for the thumb (`fingers.thumb_x/y/z`, a guess).
  Which WAY is never guessed: the sums take it each frame from that line in the world and the touched point.
- "The hand pushed second" is the body touch that already exists (b067: the hand's ball against the head, the chest,
  the other hand and the gun). The fingers do not push the hand yet.
- A left hand docked on the gun bends to nothing (it is meant to be there); the gun hand never meets its own gun.

### How hard a hit is (DRK-045)

How fast the hand closed on the head (the distance hand to nearest joint, the fastest of the last three steps), in
world units a second. Under `heads.hard_speed` (30, about 0.75 m/s): a touch, colour only. At or over it: a hit:
colour at full strength, the head turns to Jackie's eyes, one hiss; then `heads.rest` seconds in which another hit of
the same head only keeps the colour up.

### The look at Jackie

Done where the push is done, the one place a run has shown to move a head: the shader's bone numbers right after the
game's own copy (`sub_8224AB18`). The head's own line (head joint to snout) is turned onto the line to the camera,
the four joints from bone 8 on each a quarter more, all about bone 7's place, eased in and out. No game call.

## What was found for the colour and the hiss (the reader, static; `engine-research/inbox/2026-12-17-reader-heads-colour-hiss-recipes.md`)

- **Colour:** the animation state a head is drawn with carries a colour at + 32 (alpha, red, green, blue); the engine
  multiplies every surface layer of the model by it, and the game itself uses that field to turn the heads red for
  one of the powers. In our hook on the engine's "draw this model" (`sub_825E45B8`, already there for the push) the
  field is multiplied toward the touch colour for that one draw and put back after the call (the engine copies the
  state). `[verified-live 2026-12-17, simulator, n=1 picture pair]`: with `heads.test_tint` 1 both heads' faces turn
  strong red. It is a multiply, so it can only take colour away: the first guess is red (1.0, 0.22, 0.12).
- **Hiss, way 2 (the one in use):** the game's own sound, asked for by its name on the game thread (the Darkness
  object's per-tick refresh `sub_82716A58`; `sub_82343BA0(map data, name)` gives the number, the world's play call at
  vtable + 728 plays it at the object). `[verified-live 2026-12-17, simulator]`: `gam_drk_dhead_hiss_01l` gave number
  4008 every time and the play call returned with no crash, 10 hits over four runs. **Whether it is HEARD is not
  established** (nobody listened; the kept clip of the 11:39 run has the game's sound).
- **Hiss, way 1 (does not fire):** the game's own flinch of one head (`sub_82728B20`, the head's "hrt" animations) is
  only allowed from the head's idle state, read from the code as the value 4 in a byte per tentacle slot. Live, that
  byte read 0 for all five slots (`heads.hiss_slots`: "0/-1 0/0 0/1 0/2 0/3", the second number the graph token,
  which does fit the reading: slot 1 token 0, slot 2 token 1). So the offset of the state byte, or the idle value at
  this point of the story, is not what was read `[measured live, cause not known]`. Left in behind `heads.hiss` 1 / 3
  and `heads.hiss_idle`; never tried from another state (it writes that byte).

## The runs (pretend headset, session alone, NY3_Mansion, the Darkness out; `build-test-b087`)

All `[verified-live 2026-12-17, simulator]`, n as said. Scripts: `dev-archive/build-scripts/dk_fingers.py` (new:
`glide`, `smooth`, `read`), `dk_touch.py`, `dk_head_sweep.py`.

| what | reading | means |
| --- | --- | --- |
| DRK-043, `fingers.test_bend` +35 / -35, pictures | the four fingers bend back / close into a fist, both hands; the thumb swings across the palm / out to the side | the write reaches the picture; the fingers' line (X) is the curl; the thumb's line (Z) is a swing across, a guess to dial |
| DRK-043, `fingers.twice` over four runs | 0 | the game writes the finger joints afresh every frame |
| DRK-043, the left hand glided into the right hand, the hands' own bump switched off for the test (`collide.hands` 0), n=1 glide | fingers off: nothing. On: right ring -22.9, little -32.5 degrees with their gaps held at -0.2 .. 0 mm while the hand went 4 cm further in; both thumbs at their 12 degree limit, still 31 to 37 mm inside; hands apart: every bend 0.0 | the bend clears what it can and comes back; the thumb's small limit leaves the rest to the hand's push |
| the same with the hands' bump on (as shipped) | the hands are kept about 9 cm apart by the bump; only a thumb came 0.3 mm inside the forearm | as shipped, fingers seldom reach each other: the hand's ball (`collide.hand`) is the thing to shrink if Tefa wants fingers to meet first |
| DRK-044, a slow touch (0.1 m/s), n=4 | soft touch, `heads.tint1` 0.6, no hit | colour only |
| DRK-045, a fast one (1.5 m/s), n=3 | a hit, tint 1.0, `look1` 1, one hiss each | colour, look, hiss |
| a hand left resting in the head 6 s after a hit | no further hit; the look ends by itself | the rest and the hit window hold |
| DRK-045, `heads.test_look` 0 / 0.5 / 1, pictures | both heads swing their open mouths round to face the camera | the look shows |

### Three faults the runs found, and what was changed

1. **A hand resting in a swaying head was "hit" again every rest period** (15 hits in a minute). Now a hit is judged
   only in the first 0.15 s of a touch (`heads.hit_window`), and the speed is the hand's own less the head root's
   along the line to the head (the head's own sway does not count).
2. **The look folded the neck flat, then rolled the head on its side.** First every joint turned about one place;
   then a true curl but by the shortest way round. Now the neck curls about the world's up line only (six joints from
   bone 5, each a sixth more, about the joint before it) and the head alone tips up or down to the eyes (at most 60
   degrees).
3. **A slow touch was twice judged a hit** (single-frame jitter between the hand's clock and the draw's). The speed
   is now the mean of four steps, not the fastest of three.

## Not established

- How any of it LOOKS and FEELS worn: the thumb's line, the bend limits, the colour, whether the turned head reads as
  "looking at me", whether the hiss is heard and is the right sound (others by name: `gam_drk_dhead_shorthiss_01`,
  `hissnap_01`, `snarl_01`, `pain_01`; `heads.hiss_name`, the side letter is added).
- Fingers against the gun and against a head: built and in the number test, not run in the game (the pretend hand's
  ball reaches a head 10 cm before its fingers do; with the gun the dock was not driven).
- The pretend hands jump from place to place, so the speeds read 2 to 5 times the asked ones: `heads.hard_speed` (30
  units a second, about 0.75 m/s) is a guess to dial with a real hand.
- The top plate of a head seems to turn less than its jaws in the look pictures: not understood, n=1 view.
- Cost in frames: not timed (a few hundred tube sums and two small hooks).

## The last run and the build

After fault 3's change (the mean of four steps): three slow touches (0.1 m/s) read 5.1, 2.7 and 1.2 units a second,
no hit; a fast one (1.5 m/s) read 32, a hit; one fast one was no hit because the head was still counted as touched
from the pass before (no new touch began); a medium one (0.5 m/s) no hit `[verified-live 2026-12-17, simulator, n as
said]`. 32 against a limit of 30 is too near, so the shipped limit is **20** (`heads.hard_speed`; 20 itself was not
run: the plan's table above says 30, the value of the runs).

Port **b087**: `build-test-b087` and `build-home-xr-b087` (the Desktop icon), program fingerprint b43826ffd853, saved
`DRK-043/v0.1.0-b073`; a last start of the test copy reached the level with the shipped values read back. Never worn.
Tefa's kept clip of the 11:39 run (the colour test, a slow touch, a hit; the game's own sound): `D:\Claude videos to
edit\the-darkness-vr\`.
