# 2027-01-02b: F-758, the heat fix inside the mod: five switches built, all off, nothing run yet (test copy b160)

Row DRK-099, fault F-758, switches DRK-115 to DRK-119. Build PC, `/pd`, Fable, 2027-01-02 ~16:00 to 17:00.
**The game was not started and nothing here has been run.** Everything below is built and number-tested only.

Tefa, 2027-01-01: "for this mod to actually be released, this has to be dealt with. if it is possible to share the work load
between processor cores and bring the temperature down, if that even makes sense, or anything else that might help, we have
to get this fixed before launching the mod."

## The thinking

- The heat is the whole chip's watts, and the PC-wide limit showed where they come from: the last clock steps of the fast
  cores (5,236 -> 4,692 MHz: 27 W less, under 2 % of the frame rate) `[measured 2027-01-01, note 2027-01-01e]`.
- `[hypothesis]` Why the last steps cost so much: on this kind of processor all cores share one supply voltage, set by the
  fastest-running core, so one thread at the top clock makes every awake core pay the top voltage. Not checked.
- A program cannot set its own top clock. What Windows offers a program for itself `[reported, Microsoft's pages read 2027-01-02]`:
  - `SetThreadInformation(..., ThreadPowerThrottling, ...)`: mark a thread as efficiency work ("EcoQoS": Windows "always selects
    most efficient CPU frequency and schedules to efficient cores"); control and state mask both `EXECUTION_SPEED` = on, both 0 =
    Windows decides again. The only levels a program can pick are this one and "high"; the levels in between are Windows' own.
  - CPU sets (`GetSystemCpuSetInformation`, `SetThreadSelectedCpuSets`): a SOFT choice of cores for a thread; `EfficiencyClass`
    higher = faster; NULL and 0 clears it; a hard affinity mask would win over it (we set none).
  - The pages do NOT say what happens to a thread that is marked efficient AND held on the fast cores. That is switch DRK-118:
    if Windows then runs the fast core at an efficient clock, it is the cap's twin inside the mod; if it runs it very slow, the
    frame rate says so at once `[hypothesis, to be measured]`.
- The engine layer does not place the game's threads at all: it ignores the game's own core choices by default
  (`ignore_thread_affinities`, `src/system/xthread.cpp`) `[inferred-static]`, so Windows spreads them over the fast cores' first threads.

## What was built

**1. `port-project/src/vr_cores_logic.h` (the rules alone) + `tests/cores` (52 checks) `[verified-numerically 2027-01-02]`**

- A thread's KIND: foreign (not ours: the graphics driver, the headset's runtime, Windows' pool: never touched), exempt (ours but
  tied to the clock: a name holding Audio, XMA, VSync or Tick: never touched), helper (our own small threads: always light), game
  (the game's threads and the drawing layer's: sorted by load).
- A game thread's GROUP by the share of one fast core it used over a second: light under 8 %, heavy from 45 %, mid between. Up a
  group at once; down only after five calm seconds in a row, one group at a time; a new thread starts heavy. A thread that ran on
  the small cores has its share multiplied by 0.60 first (0.60 is a guess for "one small core = 0.6 fast cores" `[hypothesis]`), so
  a thread sent to the small cores does not bounce back because it looks busier there.
- **The rule for each processor shape:**
  - under 6 cores or under 8 logical processors: nothing at all, whatever the switches say;
  - one kind of core, 6 cores or more: marks only; cores are chosen only by the pack, and only where every core has two threads;
  - two kinds of cores: everything.
- The pack: both threads of the LAST N fast cores; always one fast core left out; at least one place more than there are heavy
  threads (it grows by itself, or is not made at all).

**2. `port-project/src/vr_cores.cpp` (the Windows part) `[compile-verified 2027-01-02]`**

| switch | ID | what it does | start value |
| --- | --- | --- | --- |
| `cores.light` | DRK-115 | light threads -> the small cores, marked efficient | `DK_CORES_LIGHT=1` |
| `cores.mid` | DRK-116 | mid threads -> the small cores, not marked | `DK_CORES_MID=1` |
| `cores.pack` N | DRK-117 | heavy threads (and mid ones not sent small) -> both threads of N fast cores | `DK_CORES_PACK=N` |
| `cores.eco_fast` | DRK-118 | heavy threads marked efficient, held on the fast cores | `DK_CORES_ECO_FAST=1` |

- All 0 by default. With all at 0 the watcher sleeps: no thread is opened, read or changed.
- Which step runs last: threads are born all through a load, so a watcher looks once a second (new threads every second look),
  sorts, and gives a thread something only when what it should have differs from what it has. A switch turned off is undone on
  the next look, then the watcher lets go of every thread.
- Its own proof: `cores.sets` / `cores.failed` (it reads back how many cores Windows took), `cores.n_heavy/_mid/_light/_left`,
  `cores.load_*` (in fast cores), `cores.pack_places`; one `[CORES]` log line whenever a switch changes; `cores.dump 1` writes
  every thread with load, kind, group and name to the log (works with every switch off: it is also the cheap answer to "which
  threads carry the load").
- A thread is "ours" when it starts inside `darknessrecomp.exe` or a `rex*.dll` (the engine layer starts every game thread
  through its own start routine, `src/core/threading_win.cpp`) `[inferred-static]`. Our own helpers are C++ threads that start
  inside the C runtime, so each says so itself: `dkcores::ThisThreadIsAHelper()` in the five of them.

**3. SDK patch 30 (`sdk-patches/30-ui-tick-pauses`, DRK-119) `[compile-verified 2027-01-02]`**

The research lane's find (`engine-research/inbox/2027-01-02-gr-ui-tick-thread-...`, drained into this note): the engine layer's
screen-tick thread loops on "wait for the next vertical blank", which returns at once on a sleeping or virtual screen, and the
thread then takes a whole core. The loop is in our tree (`src/ui/presenter.cpp`) `[inferred-static]`. Our own few lines: after 4
waits in a row shorter than 1 ms, pause 4 ms. Off unless `DK_TICK_PACE=1`. Whether it spins in OUR runs is not known: the first
thread list of the measuring run shows it (a "foreign" thread with no name near 100 %).

**4. Test copy b160**: `build-test-b160` (exe e5a8c4fc49cf, cloned from b159 with the new exe, `rexruntime.dll`,
`rexgpu-xenos.dll`), saved `DRK-099/v0.1.0-b101`. NOT installed: the Desktop icon still starts b159 (its start file takes only
`build-home-xr-bNNN` folders). Every number test of the port: 38 of 38.

**5. `dk_heat.py --settle N`**: the waiting time before each window is settable (the sorting needs 10 s, so 20).

## Not established (all of it waits for the measuring run)

- That any switch saves a watt. Honest expectation `[hypothesis]`: `light` alone little (the light threads carry little);
  `mid` and `pack` some, with a risk to the frame rate; `eco_fast` either most of the cap's gain or a clear loss.
- That the kinds come out right (no driver or headset thread taken for ours, the sound threads exempt): `cores.dump 1` shows it.
- That a mid thread on the small cores does not lengthen the frame where the processor is the limit.
- The processor with one kind of core, and the small PC: the rules are number-tested, no such PC has run it.
- Windows 10: CPU sets exist there; "efficient" is called LowQoS there and may do less `[reported]`.
- Candidates 4 and 5 of the job (a frame limit at the headset's rate; what the drawing thread does while it waits for the
  card) need the game up: they are steps of the run plan, no code was written blind.

## What heated the first seven minutes of the run of 2027-01-01 20:59: found

Other session windows' logs of that evening `[measured, their time stamps]`: a Lanes fix round's full release test run was going
from 20:49 and was stopped at 21:01 by its own window when it noticed the headset run (already on the fault list: F-824, fixed in
Lanes 0.146.3; F-825 its twin), and the Silent Hill 2 window was cutting two clips into picture sheets from 20:59 to 21:03.
The collector could not say so itself (it keeps the game's share and the PC's total, no names): Lanes fault **F-842**.

## The run plan for the measuring (a `/lm` job; pretend headset first; nothing else heavy running on the PC)

Place as for the cap: b160 (`build-test-b160`), NY1_Chinatown at the foot of the station stairs, the game standing still,
`DK_MONO=1`, `rtv`. The bar is the cap's line: **64 W, 79 degrees on average, 0 % at 95 or more, under 2 % of the frame rate lost.**

1. Start; `dk_heat.py --idle` is not needed (31 W, 45 degrees known). `cores.dump 1`, read the `[CORES] thread` lines: which
   threads carry the load, their kinds. STOP if a driver or headset thread shows as "game", or a sound thread is not exempt: fix
   the names first. Note the busiest "foreign" thread with no name: near 100 % = the tick thread spins (then DRK-119 matters).
2. `dk_waits.py <build folder> --top 6`: any wait that wakes more than a few hundred times a second; and what the drawing thread
   ("GPU Commands") stands in while it waits for the card (candidate 5).
3. Two minutes each, 20 s settle: `python dk_heat.py --settle 20 --window 120 --rounds 1 "none:" "light: cores.light=1"
   "mid: cores.light=1 cores.mid=1" "pack3: cores.pack=3" "pack2: cores.pack=2" "eco: cores.eco_fast=1"`. After each way read
   `cores.failed` (must stay 0) and `cores.n_*`. A way that loses more than 2 % of the pairs a second is out.
4. The cap for the same sitting: `dk_heat_cap.py 0 4800 --settle 20 --window 120` (do not trust yesterday's 64 W across days).
5. The best pair of step 3 together, two minutes; then with `DK_TICK_PACE=1` at the start if step 1 showed the tick thread busy.
6. Menus and loading screens: pairs a second against the headset's rate (candidate 4). More than the headset shows = a limit is
   worth building; not more = the candidate is closed.
7. Ten minutes in the Chinatown street with the winner, the collector's temperature file read after: under 95 throughout, with
   the cap OFF, is the proof. Only then `faults.py fixed F-758`, and only then may the winner's default go to 1 (Tefa's yes, and
   a wear row: does anything stutter or crackle).
8. If nothing reaches the bar: say so plainly, with the numbers, and what is left (the game's own work per frame; an
   in-mod frame-time budget; asking Windows for less through the process's power mark as a whole).
