# What the graphics card spends its time on in the Chinatown street (DRK-073, test copy b154)

/pd then a run on the pretend headset, Fable 5.2, session alone, 2027-01-01 about 07:00 to 07:20. The Fable job of
`plans/2026-12-31-fable-until-4-january-plan.md`, its three steps. Nobody wore anything; b153 is still what the Desktop icon starts.

## The answer, short

**In the street the card's time is pixel count, spread over about fifteen lights.** There is no single fat pass to fix.
Each light is drawn as a shadow pass and then a lit pass over the whole 2560 x 2160 inner picture; after them come four
full-screen draws (the glow). With the inner picture at 1280 x 720 the same street costs the card 1.8 ms an eye instead of 6.2,
the card sits idle three quarters of the frame, and the rate is 86 eye pairs a second, where the processor is the limit.

So nothing can be built here that leaves the picture exactly the same. Two ways would change it a little, and both are for
Tefa's eyes; the one I recommend is on the board as DRK-103 (the outer part of the picture shaded more coarsely).

## Step 1: the timer (SDK patch 26, no game)

`dev-archive/sdk-patches/26-card-times-per-pass/`: while a pass ledger (patch 23) is recorded, a Direct3D time-stamp query goes
into the command list where each pass starts and stops, at each resolve and at each swap; the card's answers are written beside
the ledger as `<name>.card.tsv`. Off unless the request asks for it (a fourth word in the request file: 0 off, 1 only the swaps,
2 every pass). Reader: `build-scripts/dk_card.py` (`arm`, `table`, `kinds`, `frames`, `cost`); one place measured with the timer
off, lean and full in turns: `dk_card_run.py`.

- Number test of the game-free part: 37 of 37 `[verified-numerically 2027-01-01]`. It plays a made-up pair of frames through the
  calls in the command processor's order and writes a sample in which every time was chosen by hand.
- Number test of the reader on that sample: 31 of 31 `[verified-numerically 2027-01-01]`: the hand-added times come back, a
  frame's owners add up to its total, stamps that run backwards or did not fit are said, not summed.
- The drawing layer builds with it, errorlevel 0 `[compile-verified 2027-01-01]`. The game program came out as the same file as
  b153's (sha256 953e65d1b941), so test copy b154 = b153 + the new drawing layer only (`rexgpu-xenos.dll` abb3cfbe5570).
- Saved as `DRK-073/v0.1.0-b092` (a test copy, not installed).

## Step 2: the run `[measured 2027-01-01, simulator, rtv, DK_MONO=1, n=1 start per row, 24 frames per way unless said]`

The timer's own cost, street, three rounds of off / lean / full:

| | off | lean (swaps only) | full (every pass) |
| --- | --- | --- | --- |
| eye pairs a second between the rounds | 73.1, 73.2, 73.6, 73.4 (no recording running) | | |
| the drawing thread, ms a frame | 7.585 | 7.558 | 7.379 |
| the card, ms a frame | | 7.584 (6.11 to 9.72) | 7.326 (5.85 to 10.01) |

The full stamps read 0.2 to 0.3 ms CHEAPER than without them, which only says the frames differ by more (4 ms from the lightest to
the heaviest) than the stamps cost. At 1x1 the same comparison gave +0.10 ms (thread) and +0.02 ms (card). **The stamps' cost is
not told apart from zero**, and nothing is stamped unless a recording is asked for.

The street (NY1_Chinatown, 5 s forward from the station stairs, the rolled-down shutter on the left; a picture was looked at),
a mean frame of one eye, `street-full3`:

| what | card ms | share | passes | draws | thread ms |
| --- | --- | --- | --- | --- | --- |
| lit passes (depth + colour, 2560 x 2160) | 3.64 | 50 % | 39 | 2,321 | 3.39 |
| swap and the frame's start (holds the card's idle time) | 1.03 (least 0.26) | 14 % | | | |
| shadow passes (depth-only, whole target) | 0.89 | 12 % | 16 | 153 | 0.35 |
| four full-screen draws, no depth (the glow) | 0.87 | 12 % | 4 | 4 | 0.02 |
| the resolves (copies out of the 360's video memory), ten a frame | 0.48 | 7 % | | | |
| the depth pre-pass, 770 draws | 0.15 | 2 % | 1 | 770 | 0.54 |
| passes into the second colour format | 0.10 | 1 % | 19 | 361 | 0.47 |
| everything else | 0.08 | 1 % | | | |
| **the card's frame** | **7.23** | | | | 7.4 |

How a frame is built there (one frame's table, `dk_card.py table ... --frame 0`): a depth pre-pass; one pass of 742 draws that the
card barely feels (0.05 ms); the first lit pass of 730 draws (0.4 to 0.5 ms); then, about fifteen times, a depth-only pass of 2 to
21 draws (0.03 to 0.29 ms) followed by a lit pass of 13 to 128 draws (0.10 to 0.37 ms, once 0.80); a long run of small
one- and two-draw passes (lamps' glows, signs); then the glow: a copy of the picture, one full-screen draw, the same shader twice
with a copy between (a blur across, then down), and a last full-screen draw that reads the picture, the blurred one and a
324 x 18 strip. `[the naming of the passes is inferred from draw counts, targets and what each reads; the times are measured]`

The mansion in daylight (NY3_Mansion, the first 20 s after it is live), `mansion-day-full2`, 16 frames: the card's own work is
about 4.7 ms of a 7.8 ms frame; 2.3 ms sit in "swap and the frame's start" and 0.8 ms between hand-overs, which is the card
waiting. The rate climbed 74, 78, 90 while the level's opening ran. **There the card has room; the pretend headset's 90 is the
limit.** The water's mirror picture (the 1024 x 1536 passes) is 0.55 ms of it.

## Step 3: why the street costs that, and what could make it cheaper

The same street with the inner picture at 1x1 instead of 2x3 (one sixth of the pixels), `street-1x1-full3`:

| what | 2x3 | 1x1 | |
| --- | --- | --- | --- |
| eye pairs a second | 73.4 | 85.7 | the processor is the limit at 1x1 |
| lit passes | 3.64 | 0.92 | a quarter |
| shadow passes | 0.89 | 0.30 | a third |
| the glow's four draws | 0.87 | 0.14 | a sixth: nothing but pixels |
| the resolves | 0.48 | 0.12 | |
| the card's own work (the frame less the two waiting lines) | 6.2 | 1.8 | |
| the card waiting | 1.0 | 5.3 | |

Read as a straight line, the card's work is about 0.9 ms fixed plus 0.9 ms for every "1x" of pixels
`[hypothesis] (a line through two points, n=1 each)`. The drawing thread's time hardly moves (7.4 to 6.8 ms): the draws are the same.
And the ceiling is known now: **even with the card free, the street stops at about 86 pairs a second**, so a card saving of
more than a sixth buys nothing further until the processor side gets lighter.

Ways to make it cheaper, and what each does to the picture:

1. **The inner picture smaller: 2x2 instead of 2x3.** By the line above the card's work drops from 6.2 to about 4.4 ms
   (a third less) `[inferred, not run]`; the street would sit at the processor's limit. The picture: a third fewer rows over the
   109 degrees of height, so about 13 pixels a degree instead of 20. Softer everywhere, text and far edges first. Only whole
   numbers can be set, so there is nothing between 2x3 and 2x2. Tefa would see it.
2. **The outer part of the picture shaded more coarsely (DRK-103), recommended.** Direct3D 12's variable rate shading: the middle
   of each eye's picture keeps full detail, a ring round it is lit once per 2 x 2 pixels. Shapes and edges stay sharp (depth and
   coverage stay at full size); only the lighting's detail in the outer ring gets coarser, where the headset's lenses are least
   sharp. The lit passes and the glow are three fifths of the card's work and are nothing but pixel work, so a ring covering
   half the picture should take about a fifth to a quarter off the card `[hypothesis, to be measured]`. The card here (RTX 5080)
   can do it; the drawing layer has no such call yet (its command list is the first version of the interface; the call needs
   the fifth). Behind a switch, off; gain and picture difference measured on the pretend headset; then one look by Tefa with
   the switch live.
3. **The glow at a smaller size.** Its two blur draws work on the full inner picture and a blur holds no fine detail, so a
   quarter-size blur would look nearly the same and save about 0.4 ms an eye (6 %). But it means sending the game's own passes
   into another target inside the emulated video memory: a lot of risk for the smallest gain. Not proposed for now.
4. **Fewer lights or shorter light distances**: the game's own settings (the hook on `sub_82498C48`, already on the board as
   the next Opus step). Each light fewer is 0.15 to 0.45 ms. Tefa judges the look.

Not built: none of these leaves the picture the same, and the rule for this job is that such a thing is a question for Tefa.
Nothing in the street's frame turned out to be wasted work on the card's side.

## Not established

- One start per place, one spot per place, standing still. A fight, rain of shots, or another street may weigh differently.
- The real headset: it holds the game at its own rate, so the card's idle share will differ; the work per frame should not.
- The render-target transfers a layout change causes are issued before the new pass's first stamp, so they count as "between
  passes" (0.002 ms a frame in the street: nothing there).
- Whether the lights are already cut to their own screen rectangle by the game (a scissor) was not read. If they are not, that
  would be a picture-identical saving; a light pass of 22 draws and 858 vertices still costing 0.12 ms suggests big areas are lit.
- What would show that the stamps themselves are wrong rather than a pass being dear: a frame whose owners do not add up to its
  total, or stamps running backwards; `dk_card.py` says both, and neither happened in the 64 fully stamped frames of this run.

## Traps

- The mansion's first 20 seconds are its opening: the rate climbs while it runs. A steadier daylight window is 20 to 60 s in.
- `kinds` guesses names from numbers; "depth-only 16384 x 24576" is a pass with no viewport set (the whole target), not a huge picture.
- The recording itself slows a frame a little (the ledger hashes every draw's constants): rates are read between recordings.

Kept: the ledgers and stamp files of the three places in `dev-archive/recon/2027-01-01-card-times/` (our own numbers, no game content).
