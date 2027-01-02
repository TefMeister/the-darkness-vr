# Estacado's SDK fork carries an experimental OpenXR path (off in every released build)

**Status:** 🆕 new · **Priority:** high (for the "is someone else building this" question and for ideas). Corrects our
earlier line "no VR work on either port" (topics of 2026-10-26 and later check-ins): that line was true for the two game
repos' release notes, but the SDK fork Estacado builds on holds headset code.

Read online on 2027-01-02 through the GitHub API (source files, commit list, release notes). Nothing downloaded to the
game PC's folders, nothing built, nothing run.

## What is there

- Estacado (invinceble55-wq/Estacado-The-Darkness-Recomp) builds on its own SDK fork,
  [invinceble55-wq/Estacado-ReXGlue](https://github.com/invinceble55-wq/Estacado-ReXGlue) (a submodule, not a GitHub
  fork of rexglue-sdk; its history starts from ReXGlue v0.9.0) `[measured 2027-01-02, .gitmodules and commit list]`.
- That fork has `src/ui/d3d12/openxr_screen.cpp` (1,219 lines) and `include/rex/ui/d3d12/openxr_screen.h`, headed
  "VR (experimental): stereo frames, head and hand tracking" `[measured 2027-01-02, file read at commit b2c7f2c3]`.
- The file was in the fork's commit "Estacado 0.9.8" (dated 2026-09-28), whose message says "experimental VR and frame
  generation code compiled out of player builds" `[reported, commit message]`. So it existed before our first look at
  this port on 2026-10-26 and we missed it, because we read the game repo and its release notes only.
- The 0.16.0 and 0.16.1 release notes (2027-01-01) each say "VR is excluded" `[reported]`. The build scripts pass
  `REXGLUE_ENABLE_OPENXR=OFF` for the player package and the Linux build `[measured, scripts/build-rexglue.ps1,
  scripts/package.ps1, scripts/build-linux.sh]`. The Linux packager refuses a binary that links OpenXR or OpenVR.
- The header names a plan file, `docs/VR_PLAN.md`. It is not in either public repo `[measured 2027-01-02, both file
  trees]`. How far the work got, and whether it is still worked on, is not public `[hypothesis: parked or private]`.
- No issue, release or readme line offers VR to players `[measured 2027-01-02, release list and changelog]`.

## How their path works (from the header and the source)

All `[inferred-static 2027-01-02]`, read from the fork's source, not run.

- **Switches:** `display_vr` (off by default, needs a restart), `display_vr_screen_width_m` (2.6), and a test way
  without a headset, `display_vr_simulate` = `sbs` or `anaglyph`, with `display_vr_simulate_ipd_mm` (64),
  `display_vr_simulate_motion` (the head turns slowly, plus or minus 20 degrees) and `display_vr_simulate_hand`.
  Environment names `REX_DISPLAY_VR` and `REX_DISPLAY_VR_SIMULATE` switch frame generation off in the settings window.
- **Alternate eyes:** the game draws one eye per frame. The runtime moves the game's view by the head pose and half the
  eye distance each frame and tags that frame's swap with the view it used (bit 31 valid, bit 30 right eye, 30 bits of
  head view number). The presenter sends a projection layer with the poses the frames were drawn with, so the headset
  software can re-place each eye. Stereo shows only while both eyes have a picture younger than a quarter second;
  otherwise the flat screen shows.
- **One even field of view for both eyes,** wide enough to cover both real ones; the headset software does the rest.
- **HUD:** the finished frame minus the frame without HUD becomes a HUD picture with alpha, sent as a flat layer in
  front of the player; with hand aim it sits along the aim so the crosshair lies on the hand's ray.
- **Menus and loading:** the flat picture on a screen 2 m in front of the player. A laser pointer from the right hand
  works that screen ("stage 4").
- **Hands (stages 2 to 4):** the game's camera follows the right hand's yaw and pitch as look input; the head is drawn
  relative to that aim. The right stick turns the body. A comfort vignette strength is computed per frame. Controller
  profile: Oculus Touch (they name the Quest 3's controllers).
- **The loader** (`openxr_loader.dll`) is taken only from the program's own folder and only when `display_vr` is on.
- In the game repo, `runtime/runtime_camera.cpp` has a dump for this work (`DARKNESS_VR_VIEW_DUMP=1`): the game's
  416-byte view block written as numbers, "off in every player launch".

## What it means for us

- **Nobody is shipping a VR build of this game yet.** The code is compiled out of every download and the notes exclude
  VR by name. Under our own rule (a game someone else is already making VR is watched, not built), this is a thing to
  watch, not a reason to stop: our port is worn in the headset daily and theirs is an unreleased experiment
  `[hypothesis: judgement, Tefa decides]`. Worth a line in the watch list, and a look at this file at every check-in.
- **Their design differs from ours where it matters.** Alternate eyes (one eye a frame) is the cheap way in and the
  one that gives two game moments in the two eyes while turning (what we call eye lag); we draw both eyes each frame.
  Their hand aim steers the game's camera; ours has the hands and guns in the world.
- **Ideas worth a look, not code to take:** the HUD as "finished frame minus HUD-less frame" (no need to find the HUD's
  draws one by one; bears on DRK-108, the B HUD showing only the ammo count, and DRK-106, the Darkness' subtitles at
  the HUD's place); the frame tag that carries the head view number through the game's own swap, so each picture is
  sent with the exact pose it was drawn with; the built-in test ways (`sbs`, `anaglyph`, a slowly turning head) that
  need no headset and no simulator.
- Licence of the fork's file header: BSD 3-Clause (as ReXGlue). Ideas are free to use; any copied line would need the
  licence text and credit. None was copied.

## Also in Estacado since 0.9.8 (eleven releases, 2026-12-28 to 2027-01-01)

All `[reported 2027-01-02, changelog]`.

- 0.10.0: **60 and 120 world updates a second as experimental options** (the game's own is 30), from a contributor's
  pull request (#43). Bears on anything of ours that depends on the 30-a-second stepped copy of the player (DRK-088,
  the gun jumping on stairs going up).
- 0.11.0 to 0.13.0: settings inside the game, a photo mode with a free camera that pauses the world, frame generation
  (NVIDIA only), screen-space contact shadows, automatic texture upscaling.
- 0.14.0 and 0.15.0: a Vulkan way, a native Linux player, path-traced lighting on Direct3D 12.
- 0.16.1: scaled colour and depth surfaces loaded without an extra copy on Direct3D 12 and Vulkan: their own numbers at
  3840 x 2160 on one PC, street 115.9 to 132.9 frames a second, combat 92.6 to 100.4 (two short runs a scene). Small
  mouse and right-stick movements kept between frames.

## Sources

- https://github.com/invinceble55-wq/Estacado-ReXGlue (files `src/ui/d3d12/openxr_screen.cpp`,
  `include/rex/ui/d3d12/openxr_screen.h`, commit b2c7f2c3 of 2027-01-01)
- https://github.com/invinceble55-wq/Estacado-The-Darkness-Recomp (releases v0.9.9 to v0.16.1, `CHANGELOG.md`,
  `scripts/build-rexglue.ps1`, `scripts/package.ps1`, `runtime/runtime_camera.cpp`, `runtime/pc_settings_ui.cpp`)
