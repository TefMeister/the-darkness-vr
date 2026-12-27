# 2026-12-27b: DRK-073 stage 0 run; the water's mirror picture drawn once per eye pair (port b112, SDK patch 24)

Session alone, pretend headset, NY3_Mansion, 02:45 to 03:10. Tefa's clue: "the mansion where jackie arrives by boat, that
is a heavy spot, game is clearly running under 72fps there, but only when the light is out, right after arriving. when it
gets dark, game starts running better". Installed at the end: `build-home-xr-b112`.

## 1. The pass ledger works in the game (SDK patch 23) `[verified-live 2026-12-27, n=3 starts]`

- `dk_place.py` passes `DK_PASS_LEDGER` on; `dk_passes.py arm` got its file within a second every time (8 ledgers).
- Eyes alternate 0, 1; the pass count of the two frames of a pair is equal; no record dropped.
- The serial in the F line counts swaps, so a pair is two serials in a row (not "the same serial" as the plan wrote).
- The level goes from daylight to night by itself (dark about 120 s after it is live), so "daylight against dark" is two
  ledgers from one start. Some starts put Jackie on the beach, one put him on the boat ride (the arrival itself).

## 2. What one frame is `[measured, ledgers day / dark / dayd / darkd]`

| | daylight, first second | dark |
| --- | --- | --- |
| time on the drawing thread, one eye | 11.5 to 13.5 ms | 7.5 to 10 ms |
| passes / resolves | 144 / 16 | 59 / 16 |
| draws / vertices | 8,811 / 2.6 million | 5,745 / 1.4 million |
| inside passes | 10.4 ms | 6.2 ms |

**Every frame draws the whole scene twice.** First into a 512 x 512 viewport of the same 1280-wide surface (depth pass,
lit pass, the sun's or lamp's passes over every object again), resolved 512 x 512 into the texture at 0x0E64A000; then the
real 1280 x 720 view the same way. Three draws of the real view (23,814 vertices: the water) read that texture: it is the
**water's mirror image**. Its share:

- daylight: 4,961 of 8,811 draws, 6.4 of 10.4 ms;
- dark: 2,935 of 5,745 draws, 3.6 of 6.2 ms.

Each object is drawn about six times per view (a depth pass and one pass per light), so the draw count is objects x
passes x 2 views x 2 eyes. Daylight has more objects in view (1,140 against 686 per pass) and, in the first seconds, 85
more small passes (pairs of 1 and 2 draws that read the resolve at seq 12; not looked into).

## 3. The five questions

1. Which passes are the same for both eyes: **almost none**. `eyes` finds 290 draws, 0.65 of a pair's 26.6 ms (2 %):
   clears and screen rectangles. There is no shadow map drawn from a light's own view. Skipping eye-independent passes
   (the plan's first idea for stage 1) is worth nothing here.
2. Daylight against dark: no extra kind of big pass; more objects and the small passes above. Tefa's clue is the object
   count and those passes, not shadow maps.
3. Which passes read an earlier picture: the water reads the mirror image; the lit passes read the resolve at seq 12 / 41;
   the tail is the post chain (160 x 96 and 328 x 24 resolves, three rounds each).
4. Where the time is: inside the passes 62 to 82 % of the drawing thread's frame; the rest is between them.
5. `dk_threads.py` was not run (the session went to the finding below instead).

## 4. Stage 1 as built: the mirror picture once per pair (SDK patch 24 + `vr_mono.cpp`)

The second eye's frame of an intact pair leaves the mirror picture out: every draw whose viewport is 512 x 512, and every
resolve that follows such a draw, is skipped by the drawing layer, so the texture keeps the first eye's picture and the
second eye's water reads it.

- The port's main thread knows the eye when a packet starts to play (`sub_8259E050`), before any of its draws are
  issued; it writes "frame N leaves out a 512 x 512 viewport" into a table (`dkmono::NotePlay`). The drawing thread asks
  once per frame (`dk_frame_mono_size`). Intact = the packet played just before was the first eye with the sequence
  number one lower; otherwise the frame is drawn in full.
- First try told the picture by SURFACE PITCH 512 and did nothing: the mirror image is drawn into the same pitch-1280
  surface (the ledger's "1024x1536" is its viewport times the draw scale). `[disproved 2026-12-27]`. The frame rates
  "gained" in that run (+5 %, -1 %) were noise; the ledger showed the second eye still at 5,750 draws.
- With the viewport rule `[verified-live 2026-12-27, simulator, b112]`: the second eye's frame has 2,810 draws against
  5,745, and 4.4 ms inside passes against 6.6.

| where | off | on | |
| --- | --- | --- | --- |
| dark, standing on the beach, 3 rounds of 10 s | 64.5 / 63.9 / 65.0 pairs a second | 71.8 / 71.9 / 71.6 | +11 % |
| the boat ride in daylight, 3 rounds of 6 s | 46.2 / 59.2 / 62.8 | 62.6 / 65.6 / 69.1 | +17 % (the scene itself gets lighter as it goes) |
| daylight, first 25 s on the beach, 2 rounds of 5 s | 43.3 / 50.0 | 49.1 / 63.1 | +20 % (the same caveat) |

Pretend headset, n=1 start each: the dark figures are steady, the daylight ones ride on a scene that changes. 1 frame of
29,313 had no entry in the table (drawn in full).

- The picture: the simulator's red/cyan view of both eyes together, daylight on the beach, switch on: water, mirror
  image of the lighthouse, no ghosting or missing water. The right eye alone could not be captured.
- What it costs, by the rule: both eyes see the same mirror picture, so what is mirrored lies flat at the water's
  picture distance. For Tefa's eyes, worn.
- Why not more than +11 to +17 % when half the second eye's draws go: the drawing thread is not the only thing a frame
  waits for. The game's own threads still build and play the whole packet for the second eye, mirror picture included
  (only the drawing layer skips it). Leaving it out THERE (the packet's mirror view not built at all for the second eye)
  is the next step and should give more.
- Switch: `mono.on` (live), `DK_MONO=1` at start; `mono.w` / `mono.h` the viewport; `mono.frames / asked / missed`.
  `dk_mono_ab.py` (new) measures off against on in one run. `tests/mono` 14 checks.

Builds: b111 (pitch rule, did nothing, test folder only), **b112** (viewport rule). `build-home-xr-b112` = b110's folder
+ the new program, map and `rexgpu-xenos.dll` (patches 23 and 24 inside; the ledger sleeps unless `DK_PASS_LEDGER` is
set) + `DK_MONO=1` in `dk_vr_headset_hands.ps1` (kept if set before the script).

## 5. What this means for the big job (both eyes from one draw stream)

- The plan's stage 1 ("skip what is the same for both eyes") is empty for this game; this note's stage 1 took its place.
- The whole remaining cost is "the same objects drawn again from a camera 6 cm to the side": stage 2 (one draw stream,
  two eyes) is the job, as the plan expected. Its ceiling is now smaller and clearer: with the mirror picture already
  shared, the second eye is 2,810 draws.
- Cheaper things the ledger points at, before or beside stage 2:
  1. the mirror picture left out on the game's side for the second eye (above);
  2. the mirror picture at half rate or with fewer objects for BOTH eyes (it is 51 to 56 % of the first eye too): the
     game has a setting for it or the packet can be told; not looked for;
  3. the 85 small daylight passes: what they are.

## Not checked

The real headset; any level but NY3_Mansion (a 512 x 512 viewport may be something else elsewhere: a screen in the
world, a camera view); a long session on the new drawing-layer library; `dk_threads.py`; what the right eye alone shows.

## 6. Added the same night: the mirror picture for every N-th pair only (port b113), and what is installed

`mono.every` (live) / `DK_MONO_EVERY` (at start): 1 = every pair's first eye draws the mirror picture (b112); 2 = every
second pair, both eyes of the pairs in between read the picture kept. After a filler or a loading screen the next first
eye always draws it. `tests/mono` 19 checks. `[verified-live 2026-12-27, simulator, b113, n=1 start]`:

| where | every 1 | every 2 | |
| --- | --- | --- | --- |
| dark on the beach, 3 rounds of 8 s | 71.5 / 71.4 / 71.7 | 75.2 / 74.8 / 75.6 | +5 % |
| daylight, first 40 s, 3 rounds of 5 s | 48.9 / 58.3 / 66.0 | 52.8 / 69.3 / 71.5 | +12 % (the scene lightens as it goes) |
| dark, switch off against on (every 1), 2 rounds | 65.2 | 71.6 | +10 % |

So in the dark: 65 pairs a second with nothing, 72 with the picture once per pair, 75 with it every second pair.
Caveat: the "once per pair" figure sits at 71.4 to 71.9 in every round, which is the pretend headset's own 72: it may be
held there by the headset's pace and the true gain may be larger; every 2 went past it, so it is not a hard stop.
Not judged: how the water looks with every 2 (mirrored things at half the rate, trailing a head turn by one pair).

**Installed: `build-home-xr-b113`** (saved `DRK-073/v0.1.0-b086`; b112 is `b085`), start script with `DK_MONO=1`,
`DK_MONO_EVERY` not set (= 1). To try every second pair worn: set `DK_MONO_EVERY=2` before the start script, or
`mono.every 2` through the bridge while playing.

Tool notes: `dk_mono_ab.py --var mono.every --off 1 --on 2` compares any switch; `mono.asked` counts the frames the
drawing thread began, so it is a live frame counter. The simulator's capture gives the left eye or the red/cyan pair,
never the right eye alone. My own slip: a stray `dk_two_all.py` in one run's chain started the two-hand test for a few
seconds before I stopped it; no harm, the level was restarted.
