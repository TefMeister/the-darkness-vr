# SDK patch 23: the pass ledger (2026-12-26, DRK-073 stage 0)

Takes a frame apart into passes and resolves and writes them as a tab-separated file. Does nothing unless
`DK_PASS_LEDGER=<path>` is set (then: one look for `<path>.go` every 20th swap; a few frames recorded on request).

- `dk_pass_ledger.h` -> `include/rex/graphics/` (the record and the file; no graphics API, no game).
- `dk_pass_ledger_test.cpp` -> `tests/` (number test, 45 checks; from the SDK root:
  `clang++ -std=c++20 -O2 -Iinclude tests/dk_pass_ledger_test.cpp`; with a file name as its argument it writes the
  made-up sample kept here as `sample-ledger.tsv`).
- `apply.py <sdk root>`: copies the two files and makes 11 edits in `texture/cache.h` (what a bound texture is), the
  Direct3D 12 `command_processor.h/.cpp` (pass begin and end, each draw, the swap, the request file) and
  `render_target_cache.cpp` (each resolve). Stops without writing if a block is not found exactly once.
- Applies on v0.10.0 + patches 04 to 22. Only `rexgpu-xenos.dll` changes.
- Asking and reading: `dev-archive/build-scripts/dk_passes.py` (its test: `dk_passes_test.py`).

State: built, errorlevel 0 `[compile-verified 2026-12-26]`; never run in a game. The run and what each outcome means:
`modding-notes/2026-12-26e-drk-073-preparations-pass-ledger-eye-matrix-sdk-map.md`.
