# SDK patch 22: guest-memory uploads moved in front of a submission's draws (2026-12-25, DRK-011)

Off unless `DK_HOIST_UPLOADS=1`. `DK_UPLOAD_STATS=<file>` writes counters every 200 submissions, with it on or off.

- `dk_upload_hoist.h` -> `include/rex/graphics/` (the rules, no graphics API).
- `dk_upload_hoist_test.cpp` -> `tests/` (number test; build: `clang++ -std=c++20 -O2 -Iinclude tests/dk_upload_hoist_test.cpp`).
- `apply.py <sdk root>`: the edits to `shared_memory.h/.cpp`, the Direct3D 12 `shared_memory.h/.cpp` and
  `command_processor.cpp` (start and end of a submission). After it, add `<cstdio>` and `<cstdlib>` to the includes of
  `src/graphics/d3d12/shared_memory.cpp`.
- Applies on v0.10.0 + patches 04 to 21. Only `rexgpu-xenos.dll` changes.

Why and what is not established: `modding-notes/2026-12-25b-uploads-moved-in-front-of-the-draws-b100-built-not-run.md`.
