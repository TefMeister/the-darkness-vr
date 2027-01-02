# 2027-01-02d: F-758, two spinning waits fixed in the engine layer: no watts saved; and at the headset's own 72 the street is just as hot

Rows DRK-099, DRK-121, DRK-122, fault F-758. Build PC, Opus, `/pd` then the pretend headset, session alone, 2027-01-02 ~17:15 to 17:50
(Tefa, passing it on: "another window is saying you gotta carry on with the heat issue job"). Test copy b161 (`build-test-b161`, exe 116897c3f489) = b160 + SDK patch 31. Every
start with the Silent Hill 2 frame-generation add-on off for this program (`XRFG_DISABLE_OFXR_BRIDGE=1`).

## A correction first (to note 2027-01-02c, and to the board, the activity log and what Tefa was told)

**"Standing still the game's own threads use under two cores, the PC's other programs more than that" was WRONG.** It was read from the
first start of that session, the one the add-on had halved to 45 pairs a second. In normal play `[measured 2027-01-02, 12 s, station
stairs, 81 pairs a second]`: the whole PC 4.2 cores busy, **the game 2.5 of them**, OBS 0.28, Windows' antivirus 0.24, the desktop 0.21, the
rest under 0.2 each. The drawing thread ("GPU Commands") uses 86 to 94 % of a core, the main thread 40 to 50, the game thread 39 to 47.
So the game itself is the bigger part of the heat. The watts table of that note was measured without the add-on and stands.

## What was built: SDK patch 31, two switches, both off

- `rest.timer 1` (DRK-121, `DK_REST_TIMER=1`): the engine layer's timer thread ticks a clock for the game every millisecond, and waited by
  spinning: 4,092 pauses and nineteen yields before its first sleep, a thousand times a second `[inferred-static, disruptorplus spin_wait.hpp]`.
  Now it sleeps until the next tick. The library's own sleeping version does not compile (two arguments swapped), so the wait is ours.
- `rest.gpu_spins N` (DRK-122, `DK_REST_GPU_SPINS=N`): out of work, the drawing thread looked up to 500 times before it rested.

Proof that they do what they say `[measured, n=1]`: the timer thread 12.5 % -> 1.6 % of a core, still 1,000 looks a second, its latest call
2.7 ms late against 2.5 ms before; the drawing thread's empty looks 11,568 -> 544 a second. It runs out of work only 24 times a second at
the stairs and twice a second in the street: it is busy, not waiting.

## What they save: nothing in watts

Station stairs, pretend headset at its usual 90, standing still, 40 s after 20 s, the ways taking turns there and back `[measured, n=2 windows each]`:

| way | watts, first / second | middle | all cores busy | pairs a second |
| --- | --- | --- | --- | --- |
| nothing | 86.3 / 91.3 | 88.8 | 20.1 % | 82.1 |
| timer | 88.3 / 89.7 | 89.0 | 19.6 % | 82.5 |
| drawing thread | 90.2 / 90.9 | 90.6 | 20.3 % | 82.2 |
| both | 89.3 / 89.0 | 89.2 | 19.3 % | 81.9 |

"Nothing" itself went from 86 to 91 W while the chip warmed up: a single reading of a way, taken cold or warm, can be 5 W off. The one-round
table of note 02c has that weakness; its conclusion (nothing near the cap's 28 W) does not hang on it.

## The street at the headset's own rate: no cooler

Until now every reading was on a pretend headset at 90, where the game runs free. `OPENXR_SIM_REFRESH_HZ=72` holds it at Tefa's rate. The
Chinatown street (`dk_street.py`), standing still, no-damage cheat on `[measured 2027-01-02, n=1 start]`:

| | watts | hottest core, average / highest | time at 95 or more | pairs a second |
| --- | --- | --- | --- | --- |
| nothing, 40 s, twice | 92.7 / 96.7 | 91 / 98 and 98 / 100 | 25 % / 90 % | 70.7 / 65.0 |
| both waits, 40 s, twice | 95.7 / 96.4 | 95 / 100 and 97 / 100 | 50 % / 80 % | 67.3 / 65.2 |
| nothing, four minutes on end | 87.9 | 91 / 100 | 15 % | 67.7 |
| **the PC-wide limit, 4,800 MHz, 60 s** | **56.7** | **78 / 81** | **0 %** | **72.0** |

- **Expected and wrong: that a game held at 72 would be much cooler for a player.** In the street it does not reach 72 steadily, so it is
  not held, and the processor works as hard as before.
- With the limit the street held the full 72. Whether the limit itself helps the frame rate (a chip off its heat limit) or the street had
  grown lighter by then is NOT established: one window of 60 s, at the end, and that street's work is known to change by itself.

## Where F-758 stands

Tried inside the mod and measured: which cores the threads use (three ways), marking them efficient, longer rests (two ways), and the two
spinning waits. None saves a watt. The speed limit saves 28 to 31 W and costs no frame rate that could be seen in the street. What is left
inside the mod is real work: the drawing thread's 90 % of a core, which is the draws themselves. Making the game draw less is the frame-rate
work (DRK-104 and on), not a switch. So the release question is the one on the board for Tefa (limit as an option / readme line / neither).

## Not established

- The real headset without the cap since b153: never measured; the pretend headset at 72 is the nearest.
- Long play with the two new waits on (they are off): 15 minutes in all, no fault seen in the log, sound not listened to.
- Trap met again: the preview window's picture is all black about every second time (KNOWN.md); the log said 13,800 frames, none skipped.
