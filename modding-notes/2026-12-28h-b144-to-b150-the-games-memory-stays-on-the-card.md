# The game's memory stays on the card: 46 to 65 pairs a second in the street (b144 to b150, DRK-073)

/lm, Opus 5.6, pretend headset. Tefa: "13 go" (ideas 4, 5 and 6 of the list in `2026-12-28g-...`: the mirror less often, a second drawing thread,
the wasted steps). Built as SDK patch 25 (`dev-archive/sdk-patches/25-layer-switches-and-submit-times/`) and `port-project/src/vr_layer.cpp`.

## What was wrong

The drawing thread was sampled by function (`dk_threads.py --module`, the new `dk_callers.py`, which reads who asked for a memory copy): **a fifth of it was
copying the game's memory up to the card** `[measured, n=1, 5,000 samples]`. 5,400 pages (21 MB) an eye pair, and **95 % of them held the same bytes as at their last copy**
`[measured, n=1, 5 s]`. Cause: the SDK's setting `clear_memory_page_state` (on by default) calls every page stale after every frame.
Now a page stays until the game writes to it; one 32nd of the memory is still refreshed per frame, so a write that slipped through heals within 32 frames.

## Measured `[measured 2026-12-28, simulator, the ways taking turns]`

| place | before | after | |
| --- | --- | --- | --- |
| Chinatown, the open street (heaviest seen) | 45.8 / 48.0 | 65.0 / 67.4 | +42 % / +40 %, two starts, n=3 each |
| the mansion in daylight, mirror every pair (as worn in b116) | 72.6 | 90 | the simulator's limit; the card 93 -> 76 % |
| pages copied up an eye pair, street | 7,053 | 1,102 | |

The drawing thread now waits part of the time (75 % of a core at 90 pairs, a third of that in Windows); the game's own two threads (95 and 89 %) are what is full.

## The three ideas

- **Mirror less often: not needed.** With the memory kept, the mirror drawn for EVERY pair reaches the same 90 in daylight. The mirror stays as Tefa has worn it. (`mono.every` is there if a busier place wants it.)
- **A second thread for the hand-over to Direct3D: not built.** The timed block is 1.6 to 2.2 ms a pair at the mansion, under the 2.5 ms set beforehand, but 3.2 to 3.9 ms in the street.
  In the street the card is the limit now: 95 to 97 % busy at 66 pairs a second, with the threads at 97 (main), 92 (drawing) and 83 % (game) `[measured, n=1]`. Lighter
  drawing work alone would not raise the rate there. Take it up again only when the card has room and that thread is full.
- **Wasted steps:** keep pages = the whole gain. Requests without list and lock: 11,000 of 11,100 a pair answered the fast way, the gain inside the noise (-0 to +5 %); kept, it is tested and harmless.
  Exact pages: 3 % slower twice (364 caught writes a pair instead of 26); **dead, taken out.**

## Is it safe?

The test build kept a copy of every page and compared: pages that changed with no write caught.
- Mansion, 12 s standing: 0. Street, standing, walking, turning, walking back: 0 each. Shooting: 11, all the same page, 256 bytes of sound waves: the sound decoder's
  output beside something that is drawn. Not picture data `[inferred-static]` (from the bytes, n=1).
- The first two street runs named 6 and 3 pages: those builds hashed a page BEFORE marking it in step, so a write in between looked missed. Not real misses, as far as the corrected run shows.
- **Not looked at:** films, menus, a level change with the look on, other levels, long play. A fault would look like a thing with old shape or old picture for up to a quarter of a second. Off switch: `DK_LAYER_KEEP_PAGES=0`, live `layer.keep_pages 0`.

## A trap for the next session

`home_build_sdk_quiet.bat` writes the library to `out/win-amd64/Release/`; the one the game loads is `out/win-amd64/rexgpu-xenos.dll`, and that is built by the GAME's build. After an SDK
edit the game build alone is enough. Two street runs were done with the library before the last edit because of this; their rates stand, their page names do not count.
Also: `fingers.frames`, the rate counter, stands still in films and loads, so a window of 0.0 is a film or a death, not a freeze.

## The older checks on b150, and what comes next

`dk_regress.py`: 8 of 10 pass. The two that fail also fail with the saving switched off, so it is not the cause: solids (the known line of b132, the port walks him
back while the test looks) and lean (15 cm right, 10 down AND turned 29 degrees: 0.55 to 0.63 cm off, 0.5 allowed, three runs; it passed on b134; on the fault list).
Number tests 35 of 35. A wearable copy is made and saved as `DRK-073/v0.1.0-b090`; its folder ends in `-ready`, because the Desktop icon starts the highest `build-home-xr-bNNN` by itself.
**That icon had started b120 since this afternoon, not b116 as the notes said** (the b120 copy was made with a plain name; it was never run: its log folder is empty). b120 carries `-ready` now too, so the icon starts b116 again.

Next for the rate: what the CARD spends its time on in the street (inner picture 2x3; `dk_passes.py` names the passes, the card's own time per pass is not measured yet), then
the game's distances and lights by the hook on `sub_82498C48` (Tefa judges the look).

## Found while reading the run logs: this game runs the processor at its heat limit

Temperature log of all runs, hottest core: The Darkness 95 degrees or more in 72 % of the December samples looked at and 100 (the chip's own limit) in 30 %; on
2026-12-28 83 % and 40 % of 8,640 samples `[measured 2026-12-28]`. No other game on this PC is over 3 % at 95, with similar or higher power (106 to 109 W here).
The P-cores ran at 5.07 to 5.09 GHz on average instead of 5.29. Already so in November (40 % at 95 or more), so not from b150. Other windows were working beside
some of these runs. The likely reason is threads that wait by spinning on one core (`dk_threads.py` on b115: the main thread spins 54 % of its time) `[hypothesis]`.
A cooler wait may give frames back as well as heat. How: name the spinning waits, then a short pause or a real wait in them, one at a time, rate and heat both ways.
