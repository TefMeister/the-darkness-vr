# 2027-01-02c: F-758, the heat switches of b160 measured: none saves a watt; only the clock does, and a program cannot set its own

> ⚠️ **Corrected the same evening (note 2027-01-02d):** the thread loads below were read from the start the add-on had halved. In normal play the game uses about 2.5 of the 4.2 busy cores: it IS the bigger part. The watts table stands.

Rows DRK-099 and DRK-115 to DRK-119, fault F-758. Build PC, `/lm`, Fable, pretend headset, session alone, 2027-01-02 ~16:05 to 17:00
(Tefa: "pc all yours to launch and test it"). Test copy b160 (`build-test-b160`, exe e5a8c4fc49cf, saved `DRK-099/v0.1.0-b101`),
NY1_Chinatown at the foot of the station stairs, the game standing still, `DK_MONO=1`, `rtv`. Nothing else heavy on the PC.

## The result `[measured 2027-01-02, dk_heat.py, two minutes a way after 20 s, n=1 round, one start]`

| way | whole chip | fast cores' clock | all cores busy | eye pairs a second |
| --- | --- | --- | --- | --- |
| nothing switched | 87.1 W | 5,277 MHz | 20.1 % | 80.1 |
| `cores.light` (DRK-115) | 88.7 W | 5,275 | 20.3 % | 80.1 |
| `cores.light` + `cores.mid` (DRK-116) | 87.0 W | 5,269 | 21.0 % | 80.3 |
| `cores.pack 3` (DRK-117) | 89.6 W | 5,263 | 19.8 % | 80.6 |
| `cores.eco_fast` (DRK-118) | 90.1 W | 5,265 | 19.9 % | 80.4 |
| rests of 1 ms (`rest.nap_us 1000`, `rest.long_us 100`) | 89.5 W | 5,259 | 20.1 % | 79.6 |
| rests of 2 ms (`rest.nap_us 2000`, `rest.long_us 100`) | 88.7 W | 5,256 | 19.8 % | 77.7 |
| no limit, measured again at the end | 89.8 W | 5,263 | 20.6 % | 80.5 |
| **the PC-wide limit, 4,800 MHz** | **61.6 W** | 4,692 | 21.4 % | 79.6 |

- **No switch moves the watts: 87 to 90 W in every way, inside the spread of the two readings with nothing switched (87.1 and 89.8).**
  The limit takes 28 W off for 1 % of the frame rate, as on 2027-01-01 (27 W).
- The switches did act: `cores.failed` 0 after 265 settings of threads; with `eco_fast` the log shows 1 heavy thread (0.40 cores), 4 mid
  (0.61), 45 light (0.24), 55 never touched (0.26).
- The degrees are not compared between the ways: the chip warmed through the whole sitting (the hottest core 90 on average in the first
  window, 94 to 97 in the later ones, whatever was switched). Watts follow a change at once; the order of the ways decided the degrees.
- **A thread marked efficient and held on the fast cores (DRK-118) is NOT slowed by Windows 11 here: same clock, same watts, same frame
  rate.** The question the pages left open is answered for this PC `[measured, n=1]`.
- Longer rests save nothing and the 2 ms one costs 3 % of the frame rate.

## Why nothing moved

- `cores.dump 1` `[measured, one look of 1 s]`: standing still the game's own threads use under two cores together: "GPU Commands" 45 %,
  "Main XThread" 25 %, the game thread 25 %, `rex::thread::TimerQueue` 14 to 22 %, five more between 5 and 12 %.
  `dk_waits.py`: 106 threads, together 168 % of a core.
- ~~More than half of the load that heats the chip is NOT the game.~~ `[disproved 2027-01-02, note 2027-01-02d: the game 2.5 of 4.2 busy cores]`
- Where a thread runs, and how it is marked, changes neither how much work there is nor the clock the fast cores run at. The watts hang
  on the clock (and the voltage that goes with it), and that is set for the whole chip by Windows' power plan. A program has no call for
  its own top clock `[reported, Microsoft's pages]`, and the one mark it has did nothing `[measured]`.
- **So the fix "inside the mod, changing no setting of the player's PC" that equals the cap does not exist by way of the threads**
  `[measured for the five ways tried; for "does not exist" in general: hypothesis]`.

## Found on the way

1. **The frame-generation add-on for Silent Hill 2 (OFXR-Bridge) hooks into The Darkness too whenever its tray program runs.** It was
   started at 13:48 today and registers its layer for every OpenXR game. First start of this session: 45.0 pairs a second exactly (half of
   the pretend headset's 90), 67.7 W, and "GPU Commands" standing 56 % of its samples inside `XR_APILAYER_XRFrameBridge_diagnostic.dll`.
   With `XRFG_DISABLE_OFXR_BRIDGE=1` in the game's own start (the add-on's own off switch, for that one program): 80 pairs, 85 to 87 W.
   `[measured 2027-01-02, n=1 start each]` The first round's seven readings (all 66 to 69 W at 45 pairs) are therefore not comparable and
   are not in the table. In the real headset the Desktop icon's build would run 36 drawn / 72 shown while that tray is up: not chosen by
   anyone. Fault filed on this game.
2. **Half the pictures drawn = 20 W less** (67.7 W at 45 pairs against 87 W at 80) `[measured, two starts]`: the drawing itself is a real
   part of the heat, so a frame limit would help in places where the game draws more than the headset shows. In the headset the game is
   already held at 72.
3. `rex::thread::TimerQueue` (the engine layer's timer thread) uses 14 to 22 % of a core standing still, almost all of it waiting in
   Windows: it wakes very often. Worth a look in the SDK (`src/core`), a few watts at most `[hypothesis]`.
4. No thread sat near 100 % of a core: the screen-tick thread does not spin in these runs (monitor awake). DRK-119 was not needed here;
   the monitor-asleep case was not tried.
5. The main thread and the game thread stand about 70 % of their samples in Windows under our two rest steps (`vr_rest.cpp`), 23 to 26 %
   of a core each: the rests work, and making them longer gains nothing (table).

## What this means for F-758

- The cap (`dk_cool.ps1` from the Desktop icon's start file) stays this PC's answer: 61.6 W, 81 degrees on average, 89 at the highest in
  two minutes, 1 % of the frame rate.
- The five switches stay in the code, off. Nothing of them goes to a default. They did no harm (no frame rate lost, nothing refused).
- What is left that could be shipped, for Tefa to choose (none changes the measuring above):
  - the cap as an OPTION of the mod's own start file, off unless the player switches it on, said plainly in the readme: it lowers the
    processor's top speed while the game runs and puts it back after (it does change a Windows setting for that time);
  - a line in the readme only: "if your processor runs hot in this game, limit its top speed in Windows' power plan";
  - the few watts of the game's own: the timer thread (3), a frame limit for menus and loading if they draw more than the headset shows
    (not measured today).
- 90 W should not be 90 degrees: this processor is built for 125 to 181 W. On a PC whose cooler does what it should, the same game at the
  same 90 W stays far from the limit `[hypothesis: nobody has opened this PC]`.

## Not established

- The street in a fight, the real headset, a run of ten minutes: not done today (no winner to prove).
- Menus and loading screens against the headset's rate: not measured.
- One round only; the two readings with nothing switched differ by 2.7 W, so a gain under 3 W could hide. None of the ways is a
  candidate for the bar (64 W) either way.
- The log of the first round (with the add-on) was kept beside the pictures outside the repo; it is not evidence for the table.
