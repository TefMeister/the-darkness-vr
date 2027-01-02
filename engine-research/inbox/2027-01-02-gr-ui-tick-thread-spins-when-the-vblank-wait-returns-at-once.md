# For DRK-099 (F-758, the processor's heat): the presenter's "DXGI UI Tick" thread spins when the vertical-blank wait returns at once

From `/gr`, 2027-01-02. Speaks to board row DRK-099 and dossier notes on threads that wait by spinning.
Full write-up: `external-research/topics/2027-01-02-rexglue-0-16-a-second-renderer-and-portingpete-0-1-12.md`.

## What was found

- ReXGlue fixed this upstream on 2026-12-22 (pull request #809, commit ce51e118, in v0.16.0) `[reported 2027-01-02]`.
- `Presenter::DXGIUITickThread()` loops on `IDXGIOutput::WaitForVBlank()` whenever a UI overlay is active. On Windows
  that call returns success at once (about 0.3 microseconds) when the monitor is asleep, or on an output with no real
  vertical blanks. The thread then loops with no pause `[reported, the pull request's text]`.
- Their measurement in another game with the monitor asleep: the thread at 100.56 % of a core, 61.5 % of the whole
  program's processor time; after the fix 0.19 % of a core, the program's total from 1.60 to 0.64 cores
  `[reported, n = 4 x 4 runs, not ours]`.
- The fix: time each wait; after four waits in a row shorter than 1 ms, sleep 4 ms on the thread's own condition
  variable after notifying the waiters; the first real wait resets it. 14 lines in `src/gpu/xenos/host/presenter.cpp`
  and a 52-line header `src/gpu/xenos/host/ui_tick_pacing.h` (BSD 3-Clause).

## Does it apply to us

- `[hypothesis]` Our port stands on v0.10.0; the tick thread comes from the Xenia presenter the SDK inherited, so it
  is very likely in our tree under `src/ui` or `src/gpu` (not checked: this lane's clone has no SDK source with that
  name in it).
- `[hypothesis]` It would bite exactly in unattended runs: the monitor asleep while the game runs on the pretend
  headset or on the real one on the desk, with any overlay (the settings window, a toast, our own ImGui panels) up.
  It would not explain heat while Tefa plays with the monitor awake, unless the game's window sits on an output
  without real blanks (a virtual or streamed display).
- The row says the two spinning waits found on 2026-12-31 now sleep and what is left is six half-busy cores. So this
  is a candidate for one more core in some runs, not the whole answer.

## The cheap check (no build)

With the game up and the monitor asleep (or switched off by Windows' timer): read the per-thread processor time and
look for a thread named "DXGI UI Tick" near a whole core. Awake monitor as the control. If it shows, the upstream
patch is small enough to take alone.

## Sources

- https://github.com/rexglue/rexglue-sdk/pull/809
- https://github.com/rexglue/rexglue-sdk/releases/tag/v0.16.0 (Fixes, "Input, UI and XAM")
