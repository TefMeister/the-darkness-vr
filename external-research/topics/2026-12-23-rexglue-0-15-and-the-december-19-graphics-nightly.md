# ReXGlue v0.15.0 and the December graphics work, and DRK-011's switch: `native_2x_msaa`, off in our own file

**Status:** 🆕 new · **Priority:** medium-high. Follows the topic of 2026-12-12 (v0.12.0 to v0.14.0). Our port stands on
v0.10.0 plus our own patches. Condemned 2 uses the same SDK.

Read online on 2026-12-23 (release notes and pull request texts). Nothing downloaded, nothing copied. All
`[reported 2026-12-23]`.

## v0.15.0 (2026-12-13)

- **Less processor work for every draw:** registers are written in runs, the picture area is only set when it changes, only
  textures in use are checked again, and shader checks were cut down.
- **A counters file per frame** (`perf.counters_csv`), with graphics-card times (`perf.gpu_timing`) and a run that ends by
  itself after so many seconds (`perf.exit_after_seconds`).
- A stricter way to notice game memory changing under the graphics card (`gpu.xenos.exact_write_invalidation`), off unless asked for.
- **Breaking:** a new module system; the program refuses a game file whose fingerprint differs from the one it was built
  for; the stored pipelines are rebuilt on the first run (a slow first start is expected).

## The nightly of 2026-12-19

A set of graphics-accuracy changes, newer than v0.15.0 and not in a stable release yet:

- Fifteen linked changes, merged on 2026-12-18. Direct3D 12 brought up to what the Vulkan side can do (#796).
- Sample positions as on the console (#791, a switch that is off), and textures, vertices, colours and resolves following the console's
  rules (#797 to #799).
- Shaders and pipelines made away from the drawing thread (#788): fewer hitches the first time something is seen.
- Game memory shared with the graphics card instead of copied (#792).
- ⚠️ **Its author says so plainly:** the checks were run on a MacBook, and the Direct3D 12 code of #791 was only type-checked. Our game
  runs on Direct3D 12. Let others find the faults first.

## DRK-011: the switch for real 2x edge smoothing

The board asks which switch draws the game's 2x edge smoothing as real 2x instead of imitating it with 4x.

- It is **`native_2x_msaa`**. On by default, in v0.10.0 as in the newest version. When on, the program asks the graphics card whether it
  can do 2x for each picture format it uses, and only imitates it if one of them says no `[measured 2026-12-23, read in the source at
  v0.10.0 and today]`.
- **Our own `darknessrecomp.toml` turns it off**, and has since its first version of 2026-09-16; no reason is written down anywhere
  I found `[measured 2026-12-23]`. That alone explains the line in every log: with the switch off, the program never asks the card.
- Our reader's table of 2026-11-10 listed it as "none" for two reasons: the slow exact method (`rov`) was in use then, where the switch does
  nothing, and `DK_VR_NO_AA=1` meant nothing asked for 2x. The first reason ended the same day (b025 went to `rtv`, where it does count); the second still holds.
- **But our start scripts still set `DK_VR_NO_AA = "1"`** (since b023: the console's edge smoothing off, so every frame is drawn once instead
  of in three strips), so nothing asks for 2x and there is no doubled work to win back `[inferred-static 2026-12-23]`. The log line comes at
  every start whatever the game asks for.

## What it means for us

- **The counters file** would give our frame-time work numbers from inside the emulation layer without our own probes.
- **The cost grows with each release:** v0.12 to v0.15 each broke something. If a rebase is ever made, it is cheaper to do it
  once, to a stable release that has had the 12-18 work in it for a while, than now.
- **Not checked:** whether the Direct3D 12 barrier pair from our 2026-11-11 topic is fixed in it.

## portingpete's port of the same game

- #194: textures of the graveyard level decoded much faster (33.9 to about 60 frames a second in its handheld-like test).
- #197 (2026-12-11), and open issues #200 and #201. Nothing else since.

## Next step it unlocks

1. DRK-011 can close: the smoothing it would speed up is not being drawn. If edge smoothing is ever wanted back, set
   `native_2x_msaa = true` with it, or it costs 4x.
2. No rebase now. Look again when a stable release carries the 2026-12-18 work.
