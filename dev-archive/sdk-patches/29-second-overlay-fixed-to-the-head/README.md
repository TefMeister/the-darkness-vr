# SDK patch 29: a second picture of the game program's own, fixed to the head (2027-01-01, DRK-105)

For the dark frame that stands in for the game's own screen effect while the Darkness speaks (Tefa 2027-01-01: "turn
off these effects and just dim the whole picture with Vignette at the corners, maybe stylized vignette with barbed
tentacles moving at the side of view or something custom that doesn't attack frame rate").

Patch 19 hangs one picture in the room (the wheels). `apply.py` gives that code a second slot: the same swapchain
and upload path, but its quad layer is submitted in OpenXR's VIEW space and after the room picture, so it sits still
in front of the eyes with no frame of lag and on top of everything.

New export of `rexgpu-xenos.dll`, the same arguments as `rex_xr_overlay`:

    int rex_xr_veil(const uint8_t* rgba, uint32_t w, uint32_t h, const float pose[7],
                    float width_m, float height_m, int visible)

`pose` is in VIEW space: position (0, 0, -2) with no turn is a picture 2 m ahead of the eyes, facing them. A picture
that does not change is never uploaded again: moving, rolling and sizing it is the pose and the size only, which is
why the frame can move for nothing. The compositor blends one more layer while it is shown.

`python apply.py <sdk root>` (with `--undo` to take it out). Seven edits in three files (`xr_overlay.cpp`,
`xr_overlay.h`, `xr_output.cpp`); applied, undone and applied again on the build tree 2027-01-01
`[compile-verified 2027-01-01]`. The game program's side is `port-project/src/vr_voice_fx.cpp`.
