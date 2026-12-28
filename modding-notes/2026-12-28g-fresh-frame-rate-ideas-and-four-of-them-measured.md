# Fresh ideas for the frame rate, and the cheap ones measured (DRK-073)

/lm, Opus 5.6, b143 on the pretend headset, NY3_Mansion, standing still. Tefa looked at the pretend headset's window (32.8 pairs a second, 57.8 ms on one
frame): "i need fresh ideas for how else to deal with this". The reader's list of 14, with where the drawing thread's time goes per draw:
`engine-research/2026-12-28-reader-fresh-frame-rate-ideas.md`. Everything below: other windows were working on the PC, the ways took turns (`dk_ab.py`,
`dk_priority.py`), so only the differences count.

## Why the window said 32.8

1. The mirror saving of b113 (`mono.on`) is switched on by the headset's start file only; the test copies start without it. The installed game has it.
2. The PC was busy: my compiling, a file search of mine, another window's tests, and Windows' virus scanner checking what they touch (3.3 to 3.9 cores, more than the game's 3.5).
   33 pairs a second in the middle of it, 44 when it was over `[measured 2026-12-28, n=1]`.

## Measured `[measured 2026-12-28, simulator, busy PC]`

| way | pairs a second | against |
| --- | --- | --- |
| the whole game at High priority | 42.0 | 43.9 (n=4 each) |
| the drawing thread at the highest priority | 41.4 | 43.9 |
| ... and only on the fast cores | 43.4 | 43.9 |
| the game's own settings typed in the pause menu (`sv_wlod_...`: pre-pass, distances 600, one light) | 38 to 42, draws 5,782 -> 5,745 an eye | 36 to 40 (n=1) |
| mirror once a pair (as worn) | 49.6 | 44.3 without (n=4) |
| mirror never drawn, but still built by the game | 50.6 | 44.3 (n=4) |
| mirror neither drawn nor built | 57.4 | 45.2 without (n=3) |

**So priority is dead, and the typed settings do not reach the drawing** (the hook on `sub_82498C48` is still open).
**The mirror picture is 2,700 of 5,782 draws an eye, and it costs on both sides:** leaving it out of the drawing alone stops paying after 12 to 14 %, because the game's own thread is then as full (93 / 93 / 88 % of a core: drawing, main, game).
b114's "the game side gives little" was measured with the picture still made for every pair.

Renewed less often, on both sides (`mono.on 1`, `mono.game 1`, `mono.every N`), the PC quieter:

| the mirror picture for | pairs a second (n=4) | |
| --- | --- | --- |
| every pair, drawing side only (as worn) | 58.8 | |
| every 2nd pair | 63.8 | +9 % |
| **every 3rd pair** | **66.2** | **+13 %** |
| every 6th pair | 69.1 | +18 % |

Nothing to build: three settings. Two still pictures looked at (dark, standing still): the same. How a mirror image at a third of the rate looks while moving is Tefa's to judge.

## Next, in this order

1. `DK_MONO_GAME=1`, `DK_MONO_EVERY=3` in the headset's start file, to be worn.
2. Time the block in `EndSubmission` that plays the list into Direct3D; over 2.5 ms a pair = a second thread for it (+25 to 40 %, partly a guess).
3. The memory requests without a list and a lock; only the written page thrown away.
4. The game's distances through `sub_82498C48`.
5. The first eye's finished list played again for the second eye: only if daylight still misses 72.
