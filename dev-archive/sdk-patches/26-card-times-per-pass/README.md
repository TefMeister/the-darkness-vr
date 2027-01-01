# SDK patch 26: the graphics card's own time, per pass (2027-01-01, DRK-073)

The pass ledger (patch 23) times the DRAWING THREAD. This adds the CARD's time: while a ledger is recorded, a Direct3D 12
time-stamp query goes into the command list where each pass starts (B) and stops (E), at each resolve (R) and at each
swap (F). When the card has answered, the stamps are written beside the ledger as `<ledger name>.card.tsv`.

Off unless asked for. The request file's text becomes `<frames> <draw lines 0|1> <tag> <card mode>`:
card mode 0 or left out = nothing (no query heap, no buffer, no command added); 1 = only the swaps (what a frame costs the
card as a whole; the measure of what the other stamps cost); 2 = every pass and resolve.

- `dk_card_times.h` -> `include/rex/graphics/` (the list of stamps and the file; no graphics API, no game).
- `dk_card_times_test.cpp` -> `tests/` (number test, 37 checks; from the SDK root, after `apply.py`:
  `clang++ -std=c++20 -O2 -Iinclude tests/dk_card_times_test.cpp`; with a file name as its argument it writes the made-up
  sample kept here as `sample-card-ledger.tsv` and `sample-card-ledger.card.tsv`, every time in it chosen by hand).
- `apply.py <sdk root>` (`--undo` takes the edits out): 12 edits in the ledger header (`pass_open()`), the Direct3D 12
  `command_processor.h/.cpp` (the heap and read-back buffer made on first use, the stamps, the read-back a few swaps later,
  the fourth word of the request) and `render_target_cache.cpp` (the resolve's stamp). Stops without writing if a block is
  not found exactly once.
- Applies on v0.10.0 + patches 04 to 25. Only `rexgpu-xenos.dll` changes; the game program is the same file as before.
- Asking and reading: `dev-archive/build-scripts/dk_card.py` (its test: `dk_card_test.py`, 31 checks, reads the sample and
  must find the hand-chosen times again); one place measured with the timer off, lean and full in turns: `dk_card_run.py`.

How a time is read: the stretch from one stamp to the next belongs to whatever the first stamp opened. After a B: that
pass. After an R: that resolve, and whatever follows it up to the next pass. After an E: a gap; inside one hand-over to the
card it is work between passes, ACROSS two hand-overs it also holds any time the card waited for the drawing thread.
After an F: the swap's own work (the copy into the eye picture, the hand-over to the headset) and the frame's start.
A frame's owners add up to its total exactly.

Limits: 32,768 stamps a recording (more are counted, not taken). The render-target transfers a layout change causes are
issued BEFORE the B stamp of the new pass, so they count as "between passes", not as the pass.
