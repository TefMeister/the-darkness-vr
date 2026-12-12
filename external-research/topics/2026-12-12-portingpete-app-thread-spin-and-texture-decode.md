# portingpete's port in December: the game's application thread spins on an empty queue (nearly a whole CPU core), and faster texture decoding

**Status:** 🆕 new · **Priority:** medium (CPU headroom; our VR build runs the game for two eyes). portingpete's
The Darkness Recomp has no new release since v0.1.10 (11-12), but its main branch moved on 2026-12-01 to 12-11
`[reported 2026-12-12, pull requests #183 to #197 and their descriptions]`.

## What they found

- **The application thread busy-waits (#191, #192, for their open Steam Deck issue #117).** In 29.9 s of Canal Street
  at a 60 fps cap, the stock application thread used 28.8 CPU seconds: it ran an **empty queue pump 87.4 million
  times**. Their opt-in fix (`--app-poll notify`) makes the thread wait for a "something was published" signal plus a
  high-resolution timer after an empty pump, while the game's own fence polling is left as it was. Measured: the
  worker fell from about 92-96 % of one CPU to about 18-20 %, at the same ~60 game frames a second and the same 99th
  percentile frame time in the final matched pair. The first version without the high-resolution timer caused long
  frame gaps on four slow cores; the timer version fixed most of them. The default stays the old busy-wait.
- **Texture decoding (#193, #194):** compressed textures are now copied and expanded in larger chunks with SSE
  instructions, and buffers are reused; a dense graveyard view on a small texture budget went from about 32-34 fps to
  about 59-60 fps on four cores.
- Also merged: an Apple Silicon port with a native Metal renderer (#190), more D3D11 adapters tried when the default
  one fails (#183), Intel UHD 630 presets (#186), a frame-drop report around F9 markers (#184), video replacement
  packs (#189).

## Why it matters here

- **The size of that spin matches something the dossier already measured.** Our dossier records the engine reading
  the clock about **40,000 times a frame** (72.7 M calls in 1,800 frames), which is about 2.4 M a second at 60 fps;
  their pump ran about 2.9 M times a second. It could be the same wait loop seen from two sides `[hypothesis]`.
  portingpete's fix lives in their own runtime (which draws through the engine's own D3D11 backend, unlike our
  ReXGlue build), so it is not a drop-in for us; the **shape** of the fix is: after an empty poll, wait on an event with a short precise timeout
  instead of spinning, and keep the game's fence polling as it is.
- **What it would buy:** nearly a whole CPU core back. Our build's per-frame cost is CPU-side work too (the per-draw
  cost, two eyes), so a freed core could matter `[hypothesis: not measured on our build]`.
- **Their warning is the useful part:** a plain wait caused 33-455 ms frame gaps until a high-resolution timer was
  added. Any version of this in our build must be measured for frame gaps, not just CPU use.

## Next step

Static, no game needed: find which guest loop in our build spins when its queue is empty (start from the dossier's
clock-poll callers and the application thread's main loop), and count its calls per frame in one flat run. Only if it
is a busy-wait of that size, try the event-plus-precise-timer shape behind a switch, and compare frame gaps.

## Sources

- portingpete and contributors, The Darkness Recomp, pull requests #183, #184, #186, #189 to #194 and issue #117 —
  https://github.com/portingpete/The-Darkness-Recomp/pulls?q=is%3Apr+is%3Amerged ,
  https://github.com/portingpete/The-Darkness-Recomp/issues/117
