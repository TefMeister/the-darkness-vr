# Prepared for stage 2 of DRK-073: the eye matrix (2026-12-26)

Not an SDK patch yet: the maths of "one draw, both eyes", kept game-free and proved in numbers before any shader is
touched.

- `dk_eye_clip.h`: the matrix that moves a finished clip-space position from the game's camera to one eye
  (`M = P_eye * V_eye * inverse(V_game) * inverse(P_game)`), and a projection from a headset's four tangents.
- `dk_eye_clip_test.cpp`: 13 checks (`clang++ -std=c++20 -O2 dk_eye_clip_test.cpp`): exact for eyes apart, turned
  outward, lopsided fields of view; 0.0003 px worst error in 32-bit floats; a sky on the far plane gets no shift.

Where it will go in the SDK and what else stage 2 needs:
`modding-notes/2026-12-26e-drk-073-preparations-pass-ledger-eye-matrix-sdk-map.md`, sections 4 and 5.
