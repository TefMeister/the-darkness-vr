# SDK patch 19: the game's own picture hung in the room (2026-12-01, DRK-021)

For the weapon and power wheels. `xr_overlay.cpp` / `xr_overlay.h` are new files in `src/graphics/d3d12/`; `apply.py`
is the edit that hooks them into `xr_output.cpp` (after patch 18) and adds the file to `src/graphics/CMakeLists.txt`
(set the root path at its top first).

What it does: the game program exports nothing new; it calls the SDK's new `rex_xr_overlay(rgba, w, h, pose, width_m,
height_m, visible)` with a picture it drew (RGBA, sRGB values, alpha premultiplied), where it hangs (a pose in OpenXR
local space, facing +Z) and its size. The SDK copies the picture into a swapchain of its own only when it changes, and
while it is visible submits one quad layer after the projection layer, so it is drawn over the world. Any failure
switches the overlay off for the run (one `[XR] overlay OFF` line), never the eye pictures.

Built 2026-12-01 (compile-verified); not run yet.
