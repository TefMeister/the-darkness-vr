# A watch on the character's camera, port b047 (2026-11-29, `/pd`, static; the game was not launched)

`[ID DRK-019]`. Follows `2026-11-28f-the-ride-camera-leaves-our-hook.md`: our hook on the snake's camera
`sub_82699568` answered for only ~1.1 s of a ~45 s ride. **Nothing here has been run.**

## What was built

Port **b047** = b045 + three things. Test copy `build-test-b047` (in the game's non-Steam folder), saved as
`snake view/v0.1.0-b047`. `[compile-verified 2026-11-29]`; the two new hooks are in the link map from
`vr_snake_watch.cpp.obj` `[measured: darknessrecomp.map]`, and both the direct call (from `sub_821570E8`) and the
function table reach `sub_821DC6F8` through the hooked name `[measured: generated code]`.

1. **`vr_snake_watch.cpp`, a watch on `sub_821DC6F8`** (the character's camera; r3 = character, r4 = server,
   r5 = message). Watch only: it reads memory after the game's own call and writes log lines; it changes no register
   and no byte the game uses. One `[SNAKEW]` line per call with: message size (+44), the client data (char + 396),
   the character's state ((char + 420 >> 12) & 0xF), char + 364 bit 0x04000000, CD + 8300, + 7664, + 7676, + 8396,
   + 10302, + 7265 low bits, CD + 7468 bit 0x08000000; the **r22 object** (the character, or what `sub_8211B688`
   returned at its call inside this function, return address 0x821DCB60) and its CD + 7664 / + 7676; whether the
   snake's camera was asked (its return address 0x821DCEB4), the snake object, the CD it was handed (r6 - 8316), the
   snake's data (*(snake + 396), `sub_82697E80`), its **+ 345** (the ride state) and + 144 (the owner's number), its
   answer; and the function's own answer.
   - `ctl.snake_watch` (DK_VR_SNAKE_WATCH): 0 off; **1 (default)** = every call while either CD's + 7664 bit 0x200 is
     set (the Creeping Dark is out) or within 4 s of it coming out or going away, otherwise only a call whose readout
     changed; 2 = every call. At most `snake.watch_cap` lines (20,000) a run. At the 2026-11-28 rate (84 snake builds
     in 1.1 s, about 76 a second) a 45 s ride is about 3,500 lines.
   - Bridge readouts: `snake.watch_calls`, `snake.watch_lines`, `snake.asked`, `snake.answered`, `snake.gate7664`,
     `snake.r22`, `snake.state345`. A line `[SNAKEW] the Creeping Dark is out / is put away` marks each edge.
   - `sub_8211B688` is hooked too, only to catch its one return inside `sub_821DC6F8` (it is a plain getter: it walks
     + 584 while the linked object's CD + 20 has bit 0x08000000) `[inferred-static 2026-11-29]`.
2. **The `snake.*` variables and `ctl.snake_level` are registered at the bridge's start**
   (`dksnake::RegisterVars()` in `DkBridgeStart`), so the switch can be set before the first ride. The
   registration guard is now atomic (it can be reached from two threads).
3. Re-read while building (adds to the reader's list): before the snake branch every path reaches 0x821DCC3C, which
   needs r22's client data non-zero; r22 is the character unless the branch at 0x821DCB1C ran (no time flag, the
   server's slot 260 test failed), where it is `sub_8211B688(char)`. So the snake is asked only through r22's CD
   `[inferred-static 2026-11-29]`: if r22 changes during the ride, the snake drops out without any flag flipping.

## The one test (simulator first), and what each outcome means

`build-test-b047`, NY3_Mansion by the level jump (`dk_place.py --keep`, which now leaves VR Bench on), wait for the
scripted darkening, Y for the Darkness, the left trigger for the Creeping Dark, ride ~20 s. Read the `[SNAKEW]` lines
around the moment `[SNAKE] back to Jackie's view` is logged (~1.1 s in):

| what changes at ~1.1 s | means |
| --- | --- |
| `asked` goes 0 while `7664` / `r22.7664` keep bit 0x200 and `r22` stays | the server's object lookup of `7676` fails: the snake object's number changes or it leaves the server's list |
| `r22` changes (`b688=1`, a new object) | the snake is asked through another object's client data; the long ride's camera belongs to that object |
| `r22.7664` loses 0x200 | the ride flag is cleared early: the long part is a different mode, look for who writes + 7664 |
| `8300` becomes non-zero | a scripted camera (message 569) takes over the ride |
| `10302` or `8396` becomes non-zero with `nofwd=0` | another object answers message 32 and replaces the view after the snake |
| `asked=1 ans=0` | the snake's camera itself says no (owner lookup + 144 fails): the reader's "answers 1 on every state" is wrong |
| no `[SNAKEW]` lines at all after ~1.1 s | our view hook no longer goes through the character: the long ride's camera is built somewhere else entirely |

`345` along the ride says which ride state the long part is (3 / 4 are the states with their own branch in
`sub_82699568`).

## Also done

- `dk_place.py --keep` no longer switches VR Bench off when the script ends (`atexit.unregister(T._bench_off)`); the
  test copy's settings are still put back. Not run.
- The night's held-back notes filed: `2026-11-28f-...`, the reader's `engine-research/2026-11-28-reader-snake-steering-and-drawing.md`,
  the run's logs `dev-archive/recon/2026-11-28-snake-ride-b045/`, the two stick-holding scripts
  `dev-archive/build-scripts/dk_snake.py` and `dk_snake_seq.py`.

## Not established

Everything about the long part of the ride. Why the power stopped firing after the level restarted (5 tries). Whether
the snake's body is drawn anywhere.
