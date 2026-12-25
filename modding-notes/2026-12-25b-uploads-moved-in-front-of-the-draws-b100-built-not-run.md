# The card's cost per draw: the memory uploads between draws can now run before the frame's draws (port b100, built, NOT run)

2026-12-25 evening, Build PC, Fable, /pd. **The game was not launched; nothing here has been run in the game.** DRK-011.

## What was read (ReXGlue v0.10.0 + our patches, `src/graphics/d3d12/`, `src/graphics/shared_memory.cpp`)

- Every reader of console memory on the card (a draw's vertices and indices, a texture load, a resolve's target) asks
  `SharedMemory::RequestRanges` first. Pages the game changed since their last copy are copied up at that spot in the
  command stream: `D3D12SharedMemory::UploadRanges` turns the one 512 MB buffer every draw reads from into a copy
  destination, copies, and the next draw turns it back `[inferred-static 2026-12-25, read in our tree]`. That is the
  ~560 "memupload" ranges an eye of the 2026-11-10 trace.
- The command list is recorded first and played to the card only at the end of the submission
  (`deferred_command_list_.Execute` in `EndSubmission`), so a copy can be put in front of everything recorded without
  a second list `[inferred-static]`.
- Not changed, and not a lever: pipeline, root signature, viewport, constant buffers are already skipped when
  unchanged (the reader's table of 2026-11-10, checked again in the source).

## What was built: SDK patch 22 (`dev-archive/sdk-patches/22-uploads-moved-in-front-of-the-draws/`)

A copy runs before the whole submission when no earlier reader of that submission can tell:
1. nobody in this submission has read the page yet, or
2. the bytes earlier readers asked for are the same in the new copy as in the copy made earlier in this submission
   (the game added to the page, it did not rewrite what was drawn); and
3. the card has not written the page in this submission (a resolve, a memory export); and
4. no copy of the page in this submission stayed in place.
Anything else stays where it was. The bytes are taken once into ordinary memory and that copy is both compared and
uploaded, so a write by the game in between cannot slip through.

- `[verified-numerically 2026-12-25]` `dk_upload_hoist_test.cpp`: a model buffer, 200,000 random submissions of game
  writes, reads and card writes played in the stock order and in the new order: every read and the final buffer the
  same; 44.7 % of 2.4 million copies moved, each of the four answers reached over 250,000 times. A buffer filled front
  to back and drawn piece by piece (the case it is for): 85.3 % moved, the same result. Control: "move every copy"
  differs in 6,636 of 8,000 submissions, so the test can fail.
- `[compile-verified 2026-12-25]` the SDK builds; only `rexgpu-xenos.dll` changed (ad76c59aef21).
- **Port b100 = `build-test-b100`: a clone of `build-test-b099` with that one file.** The switch is OFF unless
  `DK_HOIST_UPLOADS=1` is set before the start script, so b100 with nothing set draws as b099 does.

## NOT established

- **Whether it buys any frame time.** That the state change of the buffer between draws is what costs the "2-3
  microseconds a draw" is still `[hypothesis]`; the 2026-11-10 trace put ~10 % of the card's time inside the uploads
  themselves, and nothing measures what the state changes cost around them.
- How many of the game's uploads the rules let through. If the game rewrites bytes it has already drawn in the same
  frame, most stay (`stayed_changed`), and the cure is elsewhere.
- How many submissions a frame has here. The rules work per submission; many small submissions an eye would leave
  little to move.
- The picture. The model proves the rules, not that every reader of the buffer goes through `RequestRanges`; the ones
  found do (draws, `primitive_processor.cpp:914`, `texture/cache.cpp:576` and `:895`, `render_target_cache.cpp:1262`).

## The run (`/lm`, simulator, session alone, after b099's own run has passed)

1. `build-test-b100`, NY3_Mansion or the alley, standing still, `DK_UPLOAD_STATS=<file>` set, switch off: 60 s.
   The file's lines give copies and state changes per submission as it is today (the first measurement of them).
2. The same with `DK_HOIST_UPLOADS=1`. Read: `pages_moved` against `stayed_*`, `state_changes`; `dk_fps.py` both runs.
3. What each outcome means:
   - most pages moved, state changes near 0, frame rate up: keep, then a still of the same view both ways and a walk
     through a busy place; then it becomes the default.
   - most moved, frame rate the same: the state changes were never the cost. Close this lead; the per-draw cost is in
     the draws themselves (next: fewer draws, the velocity pass and the depth pre-pass, `external-research` 2026-11-11).
   - most stay as `stayed_changed`: the game rewrites what it drew; look at which addresses (a counter per 64 KB).
   - most stay as `stayed_read_no_copy`: keep a copy across submissions for the pages uploaded most.
   - anything drawn wrong with the switch on (missing or exploding geometry, wrong textures): a reader that does not
     ask first; switch off, the picture must be right again in the same run.
