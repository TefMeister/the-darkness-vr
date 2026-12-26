# DRK-073 preparations: the pass ledger, the eye matrix, and the map of the drawing layer

2026-12-26, `/pd` (no game was started: Village was running on this PC). For the plan
`dev-archive/design/2026-12-26-both-eyes-from-one-draw-stream-plan.md`. What grows out of this for other games:
`dev-archive/design/2026-12-26-one-stream-stereo-what-is-universal.md`.

## 1. What exists now

| Piece | Where | State |
| --- | --- | --- |
| The pass ledger (takes a frame apart) | `dev-archive/sdk-patches/23-pass-ledger/` (`dk_pass_ledger.h`, test, `apply.py`) | number test 45 of 45 `[verified-numerically]`; in the SDK tree, `rexgpu-xenos.dll` built, errorlevel 0 `[compile-verified 2026-12-26]`; **never run in the game** |
| A test folder that carries it | `C:\NonSteam\the-darkness\build-test-b108-ledger` (b108's program, the new `rexgpu-xenos.dll` 5f05ecfe6329) | made, not started |
| The reader | `dev-archive/build-scripts/dk_passes.py` (`arm`, `table`, `eyes`, `reads`, `compare`) | test 16 of 16 on a made-up ledger `[verified-numerically]` |
| The picture comparer | `dev-archive/build-scripts/dk_picdiff.py` | self-test 7 of 7 `[verified-numerically]` |
| The eye matrix (stage 2's maths) | `dev-archive/sdk-patches/prep-one-stream/dk_eye_clip.h` + test | 13 of 13 `[verified-numerically]`; not in any build |
| A quiet SDK build | `dev-archive/build-scripts/home_build_sdk_quiet.bat` | used once: low priority, 6 jobs, for when another game runs |

The SDK tree now carries patches 04 to 23. Patch 23 does nothing unless `DK_PASS_LEDGER` is set (one pointer test per
swap). The installed build (`build-home-xr-b108`) is untouched and still has the drawing layer of 2026-12-24.

## 2. The pass ledger: what it records and why

Switch: `DK_PASS_LEDGER=<path>` in the game's environment. Then `python dk_passes.py arm <path> --frames 4 --tag
daylight` asks the running game for the next 4 whole frames (2 pairs) and waits for `<path>.daylight.tsv`.
`--draws` adds one line per draw (shader hashes and constant hashes), for stage 2.

A **pass** is a run of draws into one render-target layout (the same key as patch 16's markers); the same layout
carrying on across the end of a command list is still one pass. A **resolve** (the 360's copy of video memory into a
texture) is a record of its own. Per pass:

| Number | Answers (plan, stage 0) |
| --- | --- |
| time on the drawing thread, draws, vertices | where the frame's time goes; daylight against dark (question 1) |
| `vs_const`: a hash of the float constants the vertex shaders read, draw by draw | the same in the left and right frame of one pair = the eye does not reach the pass (question 2) |
| `ps_const`: the same for pixel shaders | differs alone = lighting that uses the eye's place |
| textures read that a resolve of the same frame wrote | the pass reads the screen or a picture made this frame (question 3) |
| the guest's `PA_CL_VTE_CNTL` over the pass | screen-space rectangles against draws that go through a projection |

`dk_passes.py eyes` lines up the left and right frame of a pair and gives each pass a verdict: `SAME FOR BOTH EYES`,
`eye moves the shapes`, `same shapes, pixel constants differ`, `DIFFERENT DRAWS`; and adds up the time and draws spent
twice for nothing. `compare` puts two ledgers side by side by kind of pass (daylight against dark).

Why the eye test is sound here `[inferred-static]`: all 420 of the game's vertex shaders take the on-screen position from
`c0`-`c3` (the object's finished matrix) after adding `c7` (`dev-archive/2026-09-16-reader-camera-constant-slots.md`), and
since b037 both eyes draw the same game moment. So a pass whose vertex constants are equal in both frames was drawn
from the same place twice. Limits, said plainly: (a) a pass with equal constants that READS a picture which differs per
eye is still eye-dependent (the `reads` command shows it); (b) a hash can only say "differs", not what differs; (c) the
time is the drawing thread's wall time inside the pass, including its waits.

## 3. The run for the next session with the game (stage 0), exact

Session alone, pretend headset. Nothing else is needed first.

```
set DK_PASS_LEDGER=D:\the-darkness-build\logs\ledger
python dk_place.py C:\NonSteam\the-darkness\build-test-b108-ledger NY3_Mansion rtv <picture prefix> --keep
   (wait until the level is live and Jackie stands still; daylight, right after the boat)
python dk_passes.py arm D:\the-darkness-build\logs\ledger --frames 4 --draws --tag daylight
python dk_passes.py table   D:\the-darkness-build\logs\ledger.daylight.tsv
python dk_passes.py eyes    D:\the-darkness-build\logs\ledger.daylight.tsv
python dk_passes.py reads   D:\the-darkness-build\logs\ledger.daylight.tsv
   (get the same spot dark: the level's later state, see KNOWN.md; then)
python dk_passes.py arm D:\the-darkness-build\logs\ledger --frames 4 --draws --tag dark
python dk_passes.py compare D:\the-darkness-build\logs\ledger.daylight.tsv D:\the-darkness-build\logs\ledger.dark.tsv
python dk_threads.py --top 4 --samples 600 --map <the SDK's rexgpu-xenos map>      (question 5, daylight)
```

What each outcome means:

| Seen | Means |
| --- | --- |
| `arm` says NOT WRITTEN | the switch did not reach the game (the launcher did not pass the environment on), or no frames are drawn. Look for "pass ledger on" in the game's log |
| daylight has depth-only passes the dark has not, with many draws | Tefa's clue confirmed: the sun's shadow maps. `eyes` should call them SAME FOR BOTH EYES: stage 1 skips them for the second eye |
| those passes are `eye moves the shapes` | the shadow maps follow the camera per eye (a cascade fitted to the view): stage 1 must first make both eyes use one fit |
| daylight and dark differ in the `scene` pass's draws, not in extra passes | the cost is more objects or dearer shaders in the light; stage 1 gains little, stage 2 carries the job |
| `eyes` shows nearly everything as `eye moves the shapes` and the time is in `scene` | as expected for the main picture: the ceiling of stage 1 is the SAME rows' share |
| frames' time adds up to far less than 1000 / pairs-per-second / 2 | the drawing thread waits on something outside the passes (the card, or the game's thread): read `dk_threads.py` before believing the table |

First thing to check in the first ledger, before reading anything else into it: the two frames of a pair carry eyes 0 and
1 and the same serial, and the pass count of left and right is equal.

## 4. The eye matrix (stage 2), proved in numbers

For a game that hands the drawing layer FINISHED positions (this one does: `c0`-`c3` hold object x camera x projection),
one matrix per eye per frame moves every vertex from the game's camera to the eye:

`clip_eye = M * clip_game`, `M = P_eye * V_eye * inverse(V_game) * inverse(P_game)`.

Checked in `dk_eye_clip_test.cpp` `[verified-numerically 2026-12-26]`: exact for eyes apart, eyes turned outward 5
degrees, and the lopsided fields of view a headset reports; in 32-bit floats the worst error is 0.0003 of a pixel on a
2064-wide eye picture, near and far (to 2500 m); a sky drawn near the camera but forced onto the far plane comes out
with no shift between the eyes (0.02 px against 5.96 px for a real thing at 10 m), which is right; a projection that
cannot be undone is refused.

What M does not do: lighting from the camera's place stays that of the game's camera; and the game must draw with a
camera whose view holds both eyes' views (or things at the outer edges are culled before they reach us): the game's
camera for one-stream drawing is the head's middle with a field of view as wide as both eyes together.

## 5. The map of the drawing layer: where each stage hooks in

SDK tree: `D:\the-darkness-build\rexglue-sdk` (v0.10.0 + patches 04 to 23). Line numbers are of that tree on 2026-12-26.

| Stage | File | Where | What |
| --- | --- | --- | --- |
| 0 | `src/graphics/d3d12/command_processor.cpp` | `DkPassMarkerUpdate` / `DkPassMarkerClose` (near 115), `IssueDraw` after the `dk_draw_ndc` block, `IssueSwap` after `dk_pass_index_ = 0`, `DkLedgerSwap` | the ledger's hooks (patch 23) |
| 0 | `src/graphics/d3d12/render_target_cache.cpp` | `Resolve`, above the marker (near 1183) | each resolve reported |
| 1 | `command_processor.cpp` | `IssueDraw` right after `render_target_cache_->Update` and the pass marker; `IssueCopy` | the second eye's draws of a skipped pass return early; its resolve is skipped too (the first eye's texture stays). The pass is known by its order and layout, the same key the ledger uses. Or, cheaper still, one level up: the game's own shadow-map function is not called for the second eye (saves the game's render thread too); the ledger says which of the two it must be |
| 2 | `src/graphics/pipeline/shader/dxbc_translator.cpp` | the vertex epilogue, between the user clip planes loop and "Apply scale for guest to host viewport" (near 966) | four `dp4` of the position against four new system constants (M's rows). Today's epilogue is `xyz = xyz * ndc_scale + ndc_offset * w`: scale and a shift that grows with depth, no term that does not, so it cannot make an eye by itself |
| 2 | `include/rex/graphics/pipeline/shader/dxbc_translator.h` | `struct SystemConstants` (near 270), its `Index` list and the name table in `dxbc_translator.cpp` (near 1947) | M's 16 floats, per eye |
| 2 | `command_processor.cpp` | `UpdateSystemConstantValues` (near 4067 before patch 23), the two `D3DDraw...Instanced` calls | M chosen per eye; the draw issued for both eyes. Patch 18's `dk_draw_ndc` already lets the game program alter one draw's screen placement: the same door can say "this draw is not in the world, leave it" (the HUD, screen rectangles) |
| 3 | `src/graphics/d3d12/render_target_cache.cpp` | `CreateRenderTarget` (1595: `DepthOrArraySize = 1`), the transfers between targets, `Resolve` | every picture gets a left and a right |
| 3 | `src/graphics/pipeline/shader/dxbc_translator.cpp`, `dxbc_translator_fetch.cpp` | texture declarations (near 2392, 3201) and the fetch | a plain 2D texture is ALREADY declared as a 2D array on this path `[inferred-static]`: a resolved picture with two layers, read at layer = eye, needs no new texture kind in the shaders, only the layer and a flag per texture |
| 3 | `src/graphics/d3d12/texture_cache.cpp` | resolved ("scaled resolve") textures and their views | two layers for pictures that came from a resolve; game textures stay single |

Two ways to play a draw for both eyes, to be settled in stage 2 by measuring, not by taste:
- **two draw calls**, the second with the other M and viewport: simple; the Direct3D calls and the driver's share
  (17 % of the drawing thread today) are paid twice, the SDK's own work per draw (40 %) once;
- **one instanced draw**, instance = eye, the vertex shader picks M and the layer or half: the driver is paid once too;
  needs the card to take the target layer from the vertex shader (present on this PC's card class; to be checked in
  the device's feature list when stage 2 starts) and care with the shaders that already use a geometry stage
  (rectangle lists, point sprites).

Not read yet (stage 3's first job): how the render target cache keys and shares its targets over the 360's video
memory, and the pixel-shader-interlock path (`rov`), which this port does not run in the headset (`rtv`).

## 6. What the proof needs that does not exist yet

Stage 2 onward is proved by pictures of the same still frame drawn both ways (`dk_picdiff.py --sbs`). That needs a
frame that holds still: the game paused or its clock stopped, the head pose fixed (the pretend headset does that), and
the picture taken from the game's own output, not a window grab with scaling. Stage 1 does not need it (its proof is
the ledger: the skipped passes are gone from the right frame and `dk_picdiff` on two ordinary frames stays within the
noise of a standing scene). To build before stage 2: a "same frame twice" switch, old way then new way, both written out.

## 7. Not checked

- Patch 23 in the running game: whether the request file is seen, the numbers plausible, the eye and serial right.
- Its cost while recording (hashes per draw): it only records a few frames, so it should not matter; unmeasured.
- Whether `dk_place.py`'s launcher passes `DK_PASS_LEDGER` on (it passes the developer-menu switches the same way).
- Everything in section 5 marked `[inferred-static]`.
