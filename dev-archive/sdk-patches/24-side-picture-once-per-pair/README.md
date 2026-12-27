# SDK patch 24: a side picture drawn once per eye pair

For the ReXGlue SDK v0.10.0 tree that carries patches 04 to 23. `python apply.py <sdk root>` (5 exact-once edits in
`d3d12/command_processor.h` and `.cpp`).

The game program may export `uint32_t dk_frame_mono_size(uint64_t frame_index)`. The drawing layer asks it once per
frame, at the frame's first draw or resolve, with the number of swaps issued so far. The answer is
`(width << 16) | height` of a viewport in guest pixels, or 0. While the answer is not 0:

- a draw whose viewport has that size is skipped;
- a draw with another viewport ends the side picture; a draw with no viewport of its own is drawn and changes nothing;
- a resolve is skipped when the draw before it was part of the side picture.

So the textures the side picture was resolved into keep what the last full frame put there.

Why by viewport: on The Darkness the mirror image is a 512 x 512 viewport inside the same 1280-pitch surface as the
main view; the surface pitch does not tell them apart (first tried, did nothing).

Measured on The Darkness (NY3_Mansion, pretend headset, 2026-12-27): the second eye's frame 5,745 -> 2,810 draws,
64 -> 72 eye pairs a second in the dark. Note `modding-notes/2026-12-27b-...`.

Game-free part: none; the rule lives in the game program (The Darkness: `port-project/src/vr_mono.cpp`).
A program without the export is not changed in any way.
