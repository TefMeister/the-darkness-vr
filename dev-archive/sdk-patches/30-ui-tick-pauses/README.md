# SDK patch 30: the screen-tick thread pauses when its wait returns at once (DRK-119, for F-758)

2027-01-02. Our own few lines for a fault ReXGlue fixed upstream on 2026-12-22 (pull request 809, in v0.16.0; found by the
research lane, `external-research/topics/2027-01-02-rexglue-0-16-a-second-renderer-and-portingpete-0-1-12.md`). We stand on
v0.10.0, so the fault is in our tree `[inferred-static 2027-01-02: the loop read in src/ui/presenter.cpp]`.

- `Presenter::DXGIUITickThread()` loops on the screen's "wait for the next vertical blank" while an overlay of ours is up. On a
  screen that is asleep, or an output with no real blanks (a virtual or streamed screen), that wait returns at once and the loop
  takes a whole core `[reported, upstream's measurement in another game; not measured in ours]`.
- The patch times each wait. After 4 waits in a row shorter than 1 ms it pauses 4 ms (ended early by a new output or shutdown).
  The first real wait ends the pausing.
- **Off unless `DK_TICK_PACE=1` is set when the game starts.** The log says once when it pauses.
- Whether the thread spins in OUR runs at all is the first thing to measure (`cores.dump 1` names every thread with its load;
  the tick thread has no name and starts outside our files, so it shows as a "foreign" thread near 100 %).

`python apply.py <the rexglue-sdk folder>`; safe to run twice.
