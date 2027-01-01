# The processor's heat: the fast cores limited to 4.8 GHz while the game runs; and the dark frame reworked (F-758, DRK-105, test copy b158)

2027-01-01 evening, Build PC, /pd then the pretend headset (session alone, the PC shared in turns with the Silent Hill 2
window), Fable. Tefa: "please deal with the darkness processor head fault if you can as a riority".

## F-758: where the heat comes from

The fix of 2026-12-31 (the two waiting threads rest, `vr_rest.cpp`) holds: nothing spins any more. The fault was opened
again by the collector on the run of 15:50 (b156): 12 % of the run at 95 degrees or more, highest 100.

- `[measured 2027-01-01, the collector's temperature files, 4 runs of this day on b156 / b157]` Every run of some
  minutes in the Chinatown street ends the same way: 87 to 93 W for the whole chip, all cores 23 to 27 % busy, the card
  96 % busy, the hottest core climbing over four to five minutes to 97 to 100. Time at 95 or more: 11 to 14 % of a run,
  25 % of its second half. A run of two minutes stays under 92.
- `[measured 2027-01-01, the same files, 3 runs of Silent Hill 2 the same afternoon]` Silent Hill 2 draws the same power
  (81 to 88 W, the card 205 W as here) and stays at 80 to 85 on average, 87 to 95 at most, 0 to 1 % at 95 or more.
- `[measured 2027-01-01]` The difference between the two games, second half of a run each: The Darkness keeps the first
  thread of all six fast cores 46 to 60 % busy at 5,150 to 5,180 MHz (their second threads 3 to 9 %); Silent Hill 2
  spreads the same work over both threads of each (36 to 52 % and 22 to 32 %) at 5,020 to 5,040 MHz. The fast cores
  read 85 to 89 on average here against 80 to 82 there; the small cores 80 to 81 against 77.
- So it is not idle spinning and not one hot thread. It is half-busy fast cores held at their very top speed, on a
  cooler that has no room left: **about 90 W already gives about 90 degrees on this PC**, with the fan at its 2,440 turns.
  A 14600K is built to take 125 to 181 W. `[measured]` the numbers; that the cooler (dust, paste, its seat, the case's
  air with the card at 205 W) is the weak part is `[hypothesis]`: nobody has opened the PC.

## F-758: the fix that was measured

Windows has a setting of its own for the highest clock speed of the fast cores (power setting `PROCFREQMAX1`,
megahertz, 0 = none; no administrator rights for the plan in use). The top speed steps cost the most power for the
least speed.

`dk_heat_cap.py 0 4800 --settle 20 --window 120` (pretend headset, b158, NY1_Chinatown at the foot of the station
stairs, the game standing still, `DK_MONO=1`) `[measured 2027-01-01, n=1 pair of two minutes each]`:

| fast cores | whole chip | hottest core, average | highest | time at 95 or more | clock | eye pairs a second |
| --- | --- | --- | --- | --- | --- | --- |
| no limit | 91.3 W | 90.0 | 95 | 4 % | 5,236 MHz | 68.8 |
| 4,800 MHz | 64.5 W | 78.7 | 85 | 0 % | 4,692 MHz | 67.6 |

Shorter windows of 40 s before it, the ways in turn `[measured, n=1 each]`: no limit 88.8 W and 90.1 W; 4,800: 63.1 W,
67.3 pairs; 4,400: 61.9 W, 66.3; 4,000: 61.5 W, 65.2. Below 4,800 nothing more is saved and the rate starts to go.
**4,800 it is: 27 W less (29 %), 11 degrees less, under 2 % of the frame rate** (inside the spread of the readings:
the two no-limit windows of 40 s read 58.5 and 69.2).

- `dev-archive/build-scripts/dk_cool.ps1 -ProcessId <the game's id> [-Mhz 4800]`: sets the limit, waits for the game
  to end, puts back exactly what was there. The value from before is kept in a small file while it runs; a run that was
  cut off is mended by the next start. Tried without the game with a stand-in program `[measured 2027-01-01]`: limit on
  while it ran, back to 0 after, the small file gone; and the cut-off case mended.
- NOT installed: the Desktop icon's start file (`start-newest-vr.ps1`) does not call it yet. That is one line after the
  game is started, and it changes a setting of the whole PC while the game is up, so it waits for Tefa's yes.
- Not measured: the real headset (there the game is held at 72, the cores wait more, so the gain should be no smaller
  `[hypothesis]`); the street in a fight; a run of ten minutes with the limit on.
- The setting is for the whole PC while it is on: every other program's fast cores stop at 4.8 GHz too.
- Trap: `dk_heat_cap.py`'s first version read the numbers after `--settle` and `--window` as limits too (25 and 40 MHz:
  Windows held the cores at their lowest usable speed, about 4,000). Fixed; those two lines of that run are not readings.

## DRK-105: the frame reworked to Tefa's words (test copy b158)

Tefa, on the first picture: "i think the edges of the vignette have to completely black so it is like a tunnel vision
and the root of the barbed branches cannot be seen so they have to go all the way into the completely black edges. when
Darkness starts to speak, it has to gradually close in, with barbed tentacles growing outwards slowly and when it stops
speaking, it has to pull back quicky but smoothly and restore the brightness of the screen."

- The rim is completely black from 0.74 of the picture's half size outward (a tunnel's wall), and pure black (no tint).
- Every tentacle starts 0.12 inside the black, so no root can be seen, and comes out of it toward the middle (reach
  0.40, thicker than before).
- It closes in over 2.5 s (`veil.in_s`): the black wall comes in from 1.9 times its size, smooth at both ends, while the
  tentacles GROW out of the black, tip first fading in, and the middle dims to 0.22. It pulls back over 0.6 s
  (`veil.out_s`): the tentacles draw back into the black, the wall leaves the view, the brightness is the game's again.
- How: the slow part is worked out once, on the watch thread (for every pixel: the rim, the tentacle's cover, and WHEN
  in its growth the tentacle gets there); one of 24 stages is then one pass over 512 x 512 pixels and one upload.
  `[measured 2027-01-01, n=1]` a real speech of 4 s: 47 uploads (24 in, 23 out); screen passes a second 2,763 before,
  2,692 during (the growth's uploads; the b157 frame read 2,765 / 2,816). Fully grown nothing is uploaded.
- Number test `tests/veil`: 28 checks (the wall is black everywhere, no root shows, the growth never goes back and never
  skips a stage, little at the start and all at the end).
- Seen on the pretend headset with the speech held up: a black tunnel with barbed branches reaching in. Not worn.
- "growing outwards" is read as: out of the black rim, toward the middle of the view. If he means the other way (from
  the middle out to the rim), `when` is turned round in `MakeMaps`; one line.
