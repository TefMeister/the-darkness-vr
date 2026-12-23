# /gr → modding lane: DRK-011's switch is `native_2x_msaa`, and our own settings file turns it off

**From:** /gr check-in, 2026-12-23. **Board row:** DRK-011 ("find the switch that draws the game's 2x edge smoothing as real 2x").
**Dossier section:** the line "the game asks for 2x MSAA and the backend emulates it with 4x".

- The switch is `native_2x_msaa`, on by default in ReXGlue v0.10.0 and today. Our `darknessrecomp.toml` has said `false` since its first
  version (2026-09-16), with no reason written down. With it off the program never asks the card, so the log line "2x MSAA is not
  supported" says nothing about the card `[measured 2026-12-23, read in the SDK source and our file]`.
- It only counts with `render_target_path_d3d12 = "rtv"`, which we have used since b025.
- **There is nothing to win today:** both start scripts set `DK_VR_NO_AA = "1"` (since b023), so the game's edge smoothing is off and no 2x
  drawing happens `[inferred-static 2026-12-23]`. The log line comes at every start whatever the game asks for.

**Suggested change:** close DRK-011 as "nothing to gain while the smoothing is off", with one note kept: if edge smoothing is ever turned back
on, set `native_2x_msaa = true` with it. In the dossier, "not supported" becomes "switched off by our own file".

Also in the topic: ReXGlue v0.15.0 and the 2026-12-18 graphics work (no rebase now; its Direct3D 12 half was only type-checked by its author).

Topic: `external-research/topics/2026-12-23-rexglue-0-15-and-the-december-19-graphics-nightly.md`.
