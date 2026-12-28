# SDK patch 25: the game's memory stays on the card, and the drawing thread's times

For the ReXGlue SDK v0.10.0 tree that carries patches 04 to 24. `python apply.py <sdk root>` (`--undo` takes exactly these edits out again).

What was wrong: with `clear_memory_page_state` on (the SDK's default) every page of the game's memory counts as stale after EVERY
frame, so everything a frame touches is copied up to the card again. On The Darkness: 21 MB per eye pair, 95 % of it the same bytes as
before, a fifth of the drawing thread's time `[measured 2026-12-28]`.

- **keep pages** (switch bit 3): a page stays until the game writes to it (those writes are caught by page protection anyway). One 32nd of
  the memory is still refreshed per frame, in turns, so a write that was not caught heals within 32 frames.
- **fast requests** (bit 0): "is this memory in step?" answered without a list and without the lock. Game-free part and its
  test: `dk_page_check.h`, `dk_page_check_test.cpp`.
- **look** (bit 2, testing): counts pages that held the same bytes, and pages that changed although no write was caught.
- Times of the hand-over to Direct3D, told to the game program once per submission.

The game program decides (exports `dk_layer_switches`, `dk_layer_submit`; The Darkness: `port-project/src/vr_layer.cpp`). A program
without them is not changed in any way.
