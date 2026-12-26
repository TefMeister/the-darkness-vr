# Both eyes from ONE draw stream: the plan (DRK-073)

Decided by Tefa, 2026-12-26, after the Geo-11 read (`modding-notes/2026-12-26d-geo-11-read-and-where-the-time-goes.md`):
"i choose the weeks of work option, i really don't want to half ass this one". And his clue from the headset: the mansion
where Jackie arrives by boat "is a heavy spot, game is clearly running under 72fps there, but only when the light is out,
right after arriving. when it gets dark, game starts running better, maybe that's a clue."
`[reported 2026-12-26, headset]`; the pretend headset agrees in size: 62 eye pairs a second there, standing still
`[measured 2026-12-26, n=1]`.

## Where we are and where this goes

| | The game moment | The game builds its drawing commands | The SDK turns them into Direct3D 12 |
| --- | --- | --- | --- |
| until b036 | once per eye | once per eye | once per eye |
| since b037 (today) | once | **twice** | **twice** |
| this plan | once | once | once, every eye-dependent draw played for both eyes |

Today's limit in the mansion is the SDK's drawing thread (98 % of a core) with the card close behind (86-92 %).

## The rule for the whole job

Today's two-run drawing is the truth. Every stage is checked by drawing the same still frame both ways and comparing the
pictures eye by eye (a picture-difference number per pass, not an opinion), and every stage sits behind a switch that is
off unless set, so the installed build never gets worse. A stage is done when its difference is zero or explained, and
it has been run on the pretend headset; worn stages are Tefa's.

## Stage 0: take the heavy frame apart (measure, nothing changed)

The daylight mansion right after the boat, and the same spot once it is dark. With the pass markers (SDK patch 16) and a
new per-pass counter: every pass of one eye's frame (its pictures, its number of draws, its share of the drawing thread's
time), in both lights. Answers wanted:
1. Tefa's clue: what daylight has that the dark does not (the sun's shadow passes are the first suspect `[hypothesis]`).
2. Which passes do not depend on the eye (shadow maps, cube maps): they are drawn twice today for nothing.
3. Which passes read the screen's own pictures (depth, the frame so far): each is a "fix per effect" later.
4. Where the camera reaches the draws (the constant slots: `dev-archive/2026-09-16-reader-camera-constant-slots.md`,
   `...-view-projection-split.md`): finished matrices per object, or view and projection apart.
5. The drawing thread by function inside `rexgpu-xenos.dll` (`dk_threads.py` with its map file), daylight.
Also in the headset's real size if the simulator's differs. Output: one note with the tables; this plan's later stages
are then put in order by size of gain.

**Prepared 2026-12-26, no game run** (`modding-notes/2026-12-26e-drk-073-preparations-pass-ledger-eye-matrix-sdk-map.md`):
the per-pass counter is SDK patch 23 (the pass ledger), built into test folder `build-test-b108-ledger`; the reader is
`dk_passes.py` (`eyes` answers question 2, `reads` question 3, `compare` question 1); question 4 is answered from the
old static read (finished matrices in `c0`-`c3`), which is why stage 2's correction is one matrix per eye, proved in
numbers in `sdk-patches/prep-one-stream/`. The exact run and what each outcome means: that note, section 3.
What of the job is universal: `2026-12-26-one-stream-stereo-what-is-universal.md`.

## Stage 1: stop drawing eye-independent passes twice (inside today's design)

The second eye's draw step skips what stage 0 found to be the same for both eyes and uses the first eye's result. No
change to how eyes are made, so it can be worn at once. This is the cheap part of the Geo-11 idea and tests the clue.
Proof: pictures equal, draws per pair down by the counted number, eye pairs a second up in the daylight mansion.

## Stage 2: one draw played for both eyes, on one pass

In the SDK: a vertex shader's finished position gets a per-eye correction (one fixed matrix per frame, added where we
translate the 360's shaders), and a draw is issued twice, left and right, into the two halves. First on the main colour
pass only, on a still frame, with everything else still two-run. Proof: that pass's picture equals the two-run one.
Unknown to settle here: whether the game uploads finished matrices (then the correction is exact for where things are,
and lighting that uses the eye's place needs its own constant swapped) or keeps the eye's matrices apart (easier).

## Stage 3: every picture the game draws into, twice

The 360's video memory emulation, its copies into textures and the textures read back later all get a left and a right
copy (or double width), keyed by eye. This is the largest piece. Proof: a whole frame from one command stream equals the
two-run frame in every pass that does not read the screen.

## Stage 4: the passes that read the screen

One at a time from stage 0's list (lighting or shadows worked out from the depth picture, reflections, the exposure
read-back, blur, the velocity pass, the screen effects we already switch off). Each gets its fix and its picture proof.
A pass that cannot be fixed is drawn the old way for the second eye (a fallback per pass, so the job never blocks).

## Stage 5: the port's own hooks

Everything of ours that counts on two draw steps per pair moves to one: the camera swap per packet, the hand solve and
the gun model's per-draw changes, the HUD draws and the room overlay, the wheels, the eye-light fix, BeG0nE's recorders.
`DK_EYES_ONE_STEP` gets a third way ("one stream").

## Stage 6: worn

Switchable in the installed build; Tefa compares old and new in the mansion daylight and in play. The old way stays in
the build as the fallback until he says it can go.

## What is not known yet (said plainly)

- How big the gain is. Stage 0 measures the ceiling; stage 1 gives the first real number.
- Which screen-reading effects this game has, and so how long stage 4 is.
- Whether the card, not the drawing thread, is the limit in the headset's size: then drawing size and DLSS-like steps
  matter more than this job, and stage 0 will show it.

`MODEL: FABLE` for stages 0 (reading the result), 2, 3 and 4; OPUS for the counters, the picture-difference tool and stage 5.
