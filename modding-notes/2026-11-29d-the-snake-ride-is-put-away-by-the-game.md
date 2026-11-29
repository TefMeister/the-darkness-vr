# The Creeping Dark's ride: the game puts the power away after a second; the camera is not dropped (2026-11-29 ~20:13, `/lm`, Fable, simulator)

`[ID DRK-019]`. One ride in test copy `build-test-b049` (it contains port b047's watch on the character's camera,
`ctl.snake_watch` 1), NY3_Mansion by the level jump, 95 s wait for the darkening, the Quest's Y, then the left trigger
held 20 s with the left stick forward (`dk_snake_seq.py 20:0,1,0,0`). Log kept outside the repo
(`logs-kept/2026-11-29-one-gun-and-snake-ride/darknessrecomp_005.log` in the build tree's folder). `n=1 ride`.

## Seen `[measured 2026-11-29, simulator, n=1 ride]`

| time | line |
| --- | --- |
| 20:15:18.885 | pad 0x0100 (Y): the Darkness out |
| 20:15:22.424 | pad 0x0200 (the left trigger) |
| 20:15:22.476 | `[SNAKE] the Creeping Dark's camera took the view`; `[SNAKEW] the Creeping Dark is out (call 13139, ... + 7664 A331)` |
| 20:15:23.565 | `[SNAKEW] the Creeping Dark is put away (call 13235, ... + 7664 B130)`; `[SNAKE] back to Jackie's view (96 snake builds ...)` |
| 20:15:26.269 | pad 0x0000, although the script held the trigger until 20:15:42 |

- **Every one of the 96 camera calls of the ride asked the snake's camera and got "yes"** (`asked=1 ans=1`, snake object
  D8579E80, its data + 345 = 1 for the first 58 calls, 2 for the last 38); 8300, 8396, 10302 were 0 throughout; the
  r22 object's flags equalled the player's.
- **Then the flags word (ClientData + 7664) went from A331 to B130 in one step and + 7676 from 227 to 0:** bits 0x200
  and 0x001 cleared, bit 0x1000 set. From that call on `asked=0`. The pad's left-trigger bit was still down.

So, against the table in note `2026-11-29-a-watch-on-the-characters-camera.md`: this is the row "the flag is cleared
early". Nothing takes the snake's camera away while the ride goes on; **the game ends the ride itself after about
1.1 s**, and the snake's own state (data + 345) had already stepped from 1 to 2 about 0.65 s in.

## Not established

- Why the game ends it. Leads, all `[hypothesis]`: the snake's state 2 is "dying / pulling back" (it hit something, or
  it is in light: the beach start); our Quest layout feeds the snake no pitch and the forward stick drove it into the
  ground; or the pretend left trigger is not seen as held by the power's own input read. The 45 s ride of 2026-11-28
  (trigger let go after 4 s) says a ride can outlive the trigger.
- Why the pad line went to 0 at 20:15:26 with the trigger still held by the script.
- No picture was taken during the ride.

## Next (no game needed)

Who writes ClientData + 7664 with 0x200 cleared and 0x1000 set, and who steps the snake data's + 345 from 1 to 2:
read both from the code, then one ride with the stick left alone and a picture every 0.3 s.
