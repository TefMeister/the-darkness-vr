# The waiting threads rest now: the processor off its heat limit (b151 to b153, DRK-099, F-758)

/lm, Opus 5.6 (the reading started on Fable), pretend headset, session alone. Tefa: "that does not sound good at all that it makes the cpu run super hot".

## The cause

Two of the game's threads wait by asking over and over, at full speed `[measured 2026-12-31, dk_waits.py, 500 samples a thread, n=1 start]`:

1. **The main thread waits for the graphics chip** in `sub_8285DEB8` (called by `sub_8285D568`): about 70 % of its time. On the 360 that step is
   32 times "rest 16 cycles" (`db16cyc`). The recompiler turns that instruction into nothing (SDK `src/codegen/builders/system.cpp`,
   `build_db16cyc`: "no effect in recompiled code"), so the loop had no rest in it at all.
   The note of 2026-12-26 calls it "a pause loop"; there was no pause in it.
2. **The game thread waits for a free frame packet** in `sub_825A4278` / `sub_825A3FD8`: read the clock, give the lock back, `sub_822360B8` (look for
   packets the chip has finished), take the lock again. What the notes of 2026-12-26 and -27 list as "a third in the game's own lock" is mostly this wait.

Both threads read 98 % of a core, whatever they had to do.

## The fix: `port-project/src/vr_rest.cpp`

Hooks in front of those two steps. `rest.mode` (main thread) and `rest.queue` (game thread), live or by `DK_REST` / `DK_REST_QUEUE`:

- 0 = as before; 1 = the processor's pause instruction; 2 = a light sleep: until the chip's read position is written (umonitor / umwait), or 20
  microseconds for the packet wait; **3 (default) = 2, and a wait longer than 0.2 ms becomes real sleeps of 0.5 ms**, which frees the core.
- The game thread rests only when `sub_822360B8` is called from the two polling places (return addresses 0x825A4388 and 0x825A4104): there it has just
  given its lock back. A rest at the clock read would hold the lock and make the other thread wait.
- A processor without the light sleep falls back to pauses, then real sleeps `[not run on one]`.

## Measured `[measured 2026-12-31, simulator, the ways taking turns, two windows of 8 s each, one start per row]`

| place | | power | hottest core | time at 95 or more | all cores busy | pairs a second |
| --- | --- | --- | --- | --- | --- | --- |
| mansion (`rtv`, holds 90) | as it was | 100.4 W | 96.2 | 69 % | 37.8 % | 89.8 |
| | real sleep | 95.8 W | 91.5 | **0 %** | 33.6 % | 90.0 |
| Chinatown street (`rtv`) | as it was | 103.5 W | 90.9 | 25 % | 42.9 % | 67.8 / 61.2 |
| | light sleep | 99.2 W | 87.9 | 0 % | 42.7 % | 68.1 / 63.5 |
| | real sleep | 98.6 W | 89.6 | **0 %** | 39.6 % | 69.0 / 68.7 |
| station stairs (`rov`) | as it was | 99.5 W | 89.0 | 12 % | 30.9 % | 43.9 |
| | light sleep | 86.9 W | 79.6 | 0 % | 30.5 % | 43.8 |
| | real sleep | 84.0 W | 82.2 | 0 % | 22.2 % | 43.8 |

- **40 seconds on end in the street with the real sleep: 90.6 on average, highest 97, 5 % of the time at 95 or more** (n=1). Better, not cured there.
- Evenness of the pictures, street, 15 s each: late for 72 a second 17 % with the real sleep, 27 % without; no hitch either way (n=1).
- The two threads went from 98 % of a core each to 26 % (stairs) and about 50 % (street).
- What is left in the street is work: the drawing thread (88 % of a core), and 3 to 4 cores of other programs (RustDesk, Windows' antivirus, OBS, the
  desktop, our own rider). The PC at rest: 31 W, 45 degrees.
- `dk_regress.py` on b153: 8 of 10, the same two as on b150 with the same numbers (solids: the known line; lean: F-757).

## Not established

- The real headset: not worn. There the game is held at the headset's own rate, so the waits are longer and the gain should be like the mansion's `[hypothesis]`.
- Films, menus and long play with the rests on: only passed through on the way to a level.
- Whether the other 360 recompilations we have (same SDK) lose `db16cyc` the same way: the same line of code, so likely `[hypothesis]`.

## Traps met

- `dk_place.py ... rov` measures the wrong thing: `rov` is the slow drawing method, the card is then the only limit (45 in every place, by chance half of the
  simulator's 90). Tefa's build runs `rtv`. The heat comparison held, the frame rate comparison had to be done again.
- `backstage.py launch ... -- python dk_place.py ...` starts an empty Python and says "started": a program given by its bare name loses every argument, only a
  full path to a file keeps them (read in its code, and the empty Python of that second was found still open). Run `dk_place.py` directly with `backstage.py
  watch` beside it, as all runs here were, or give Python's full path. The first version of this line blamed the one-game lock: wrong.
- After `dk_god.py` wait 2 s before the walk, and take a picture: the first two walks did not happen and the "street" was the station stairs.

## Tools

- `dk_heat.py`: watts, degrees, clock, load and pairs a second, for live switches taking turns (LibreHardwareMonitor's page, port 8085). Two ways: about a minute.
- `dk_waits.py`: the busy threads with their callers, which names the loop behind a shared small step.
