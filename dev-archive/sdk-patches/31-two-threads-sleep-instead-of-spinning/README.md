# SDK patch 31: two threads sleep instead of spinning (DRK-121 and DRK-122, for F-758)

2027-01-02. Two switches, both start as the engine layer always was. The port shows them as live values (`vr_rest.cpp`).

**The timer thread (`src/core/timer_queue.cpp`, `rest.timer 1`, `DK_REST_TIMER=1`)**

- Its queue waits with the disruptorplus library's spinning strategy: ten rounds of pauses that double each time (4,092 pauses together),
  then nineteen yields, and only then a sleep `[inferred-static 2027-01-02, spin_wait.hpp]`. The kernel's clock timer
  (`KeTimeStampBundle`, every 1 ms) sends it through that about a thousand times a second.
- With the switch on it is asleep on a condition variable until the next timer is due or a new one
  is queued (our own few lines: the library's blocking strategy does not compile, its arguments are swapped). The wake-up is always sent, whichever way is on, so the switch can change while a thread waits.
- On Windows the game's own timers do not go through this queue (they are Windows timers, `threading_win.cpp`): only the clock tick does.

**The drawing thread (`src/graphics/command_processor.cpp`, `rest.gpu_spins N`, `DK_REST_GPU_SPINS=N`)**

- Out of work, "GPU Commands" gives up its turn and looks again up to 500 times before it waits on its event (the source's own comment:
  the event's cost "is too high"). N is that number: 500 = as it was. The event is set whenever the game hands over new work, so a rest
  ends at once, not after its 5 ms.

Counters for the proof: `rest.timer_looks`, `rest.timer_late_us` (the latest a timer was called in the last second), `rest.gpu_idles`,
`rest.gpu_looks`, `rest.gpu_rests`; `rest.sdk 1` = the patch is in.

`python apply.py <the rexglue-sdk folder>`; safe to run twice; checks both files before it writes either.
