# ReXGlue v0.16.0, v0.16.1 and a second renderer in the nightly; portingpete's v0.1.11 and v0.1.12

**Status:** 🆕 new · **Priority:** medium. Follows the topic of 2026-12-23 (v0.15.0). Our port stands on v0.10.0 plus
our own patches. Condemned 2 uses the same SDK.

Read online on 2027-01-02 (release notes, pull request texts, one commit diff). Nothing downloaded, nothing built.
All `[reported 2027-01-02]` unless tagged otherwise.

## ReXGlue v0.16.0 (2026-12-25) and v0.16.1 (2026-12-26)

What touches drawing, speed and input:

- **A thread that ran without a pause is paced (#809).** On Windows the presenter's "DXGI UI Tick" thread waits for
  the monitor's vertical blank; when that wait comes back at once (the monitor asleep, or a display with no real
  blanks) the thread looped at full speed. Their measurement in another game: that thread at 100 % of a core, 61.5 % of
  the whole program's processor time, down to 0.2 % of a core after the fix. The fix is 14 lines in
  `src/gpu/xenos/host/presenter.cpp` plus a small header. Pointer for DRK-099 in `engine-research/inbox/`.
- **A resolve copied straight to shared memory** when no conversion, sample averaging or scaling applies.
- **Render target transfers skipped** into areas a rectangle draw overwrites in full; stencil moved only to targets
  that use it. A large texture stays valid when the processor writes next to it.
- **No flush-mode reset** emitted for three floating-point store and load instructions in recompiled code (less work in
  hot game code; needs `rexglue codegen` run again).
- **A possible deadlock between the input thread and the UI thread** in the SDL3 input driver fixed.
- Many console-accuracy fixes for textures, vertices, resolves and blending. New switches `gpu.xenos.vertex_math` and
  `gpu.xenos.texture_fetch`, each `fast` (default) or `exact`.
- More counters in the counters file (render targets, occlusion queries, memory export); frames and card zones in
  Tracy; draws labelled in RenderDoc captures.
- `rexglue shadergen`: translates a game's shaders to HLSL when the project is built, for a project with its own renderer.
- **Cost:** every program, module and driver is rebuilt; two new submodules; the Direct3D 12 driver needs `fxc.exe`
  from a Windows SDK to build; stored pipelines are made again on the first run.
- v0.16.1: saves made with `XamContentCreate` in the background were written under a wrong root name and came out
  empty or damaged (#802); several PowerPC instructions fixed (`crnot`, `crclr`, `crset`, `crmove`, `rotld`, `mftbu`,
  and `mtfsf`, whose mask was read in reverse order). No breaking change.

## The nightlies of 2026-12-26 and 2026-12-31

- **A second renderer, "XD3D" (#840, in the nightly of 12-31, API floor raised to 0.17).** It does not emulate the
  console's graphics chip. It replaces the functions of the Direct3D library inside the game (each game carries its
  own copy), so the command processor and the console's render memory drop out of a draw's path. Shaders are
  translated at build time; pipelines are built on worker threads and remembered between runs; on a PC with more
  than six logical processors a second thread makes the graphics calls. A project changes how the game draws by
  overriding C++ functions (their example: small surfaces such as shadow maps at twice the size).
  - What it asks of a project: the addresses of the game's Direct3D functions listed in the manifest
    (`rexglue list shim --group xd3d` names them), a `[shaders]` section, CMake 3.30.
  - Limits named by its author: no CTX1 and DXT3A textures, no reading of a render target on the processor, no
    drawing to a mip level other than the first, no functions that fill cube and volume textures.
  - This is the same route portingpete's port took by hand (the game's own Direct3D calls drawn directly), now
    offered by the SDK. It is the first public thing that could lift the processor limit we measured (the street
    stops at 86 eye pairs a second on the processor at a 1x1 picture, DRK-073) `[hypothesis: not measured by anyone
    for this game; a large port of our 27 SDK patches and our stereo path would be needed first]`.
- **Pad input:** a short button press is kept until the game reads the pad (#829); the stick deadzone applies in
  every direction; pad vibration stops while the window is not in front.
- Graphics, audio, input and UI drivers load as modules (#836); Direct3D 12 and Vulkan drivers share draw, pipeline
  and presentation code (#835).
- A setting for the maths of pixel shaders (`fast` keeps the host's own precision).

## portingpete's port: v0.1.11 (2026-12-31) and v0.1.12 (2027-01-01)

- **Textures kept compressed on the card** ("Original BC", `--texture-storage original-bc`): in the Chinatown street
  with both texture caches held at 256 MiB, 25.7 frames a second with RGBA against 60.0 with the compressed way, and
  14,325 against 0 repeated picture uploads in the measured window (two pairs of runs). Their own caution: the gain
  is about repeated uploads under a tight cache; colours and opacity at edges can differ.
- Optional frame pacing and mouse smoothing; their test line uses `--app-poll yield` (the application thread's empty
  polling, our topic of 2026-12-12).
- A Vulkan way on Windows through DXVK, brought by the player.
- The large water surface at Pier 19 no longer disappears at the default draw distance (#202); projected marks stay
  inside their bounds; destroyed lights stay dark with "Reduce light flicker" on (#181).
- A startup note explains that the emulated console start code can log "GPU is hung" while the picture works.
- v0.1.12: Cyrillic in the achievements menu, the power ring on Alt no longer picks a power on Alt+Tab, packaging.
- No VR work in this port `[measured 2027-01-02, release notes and commit titles since 2026-12-23]`.

## What it means for us

- Nothing here must be taken now. The one cheap, self-contained piece is the tick thread pacing (DRK-099's family).
- A rebase to v0.16 costs more with every release (module system of v0.15, shader build of v0.16, the API floor of
  0.17 in the nightly). The topic of 2026-12-12 still holds: take single fixes, not the whole SDK.
- The XD3D renderer is the thing to watch through its first stable release and its first game.
- Note: the two ports' release pages tell players to extract and start their downloads. That is text for players;
  nothing was downloaded or started here.

## Sources

- https://github.com/rexglue/rexglue-sdk/releases/tag/v0.16.0 and `/v0.16.1`; nightlies `nightly-20261226-ee0c1ff9`,
  `nightly-20261231-be739684`; pull requests #809, #829, #835, #836, #840; commit ce51e118
- https://github.com/portingpete/The-Darkness-Recomp/releases/tag/v0.1.11 and `/v0.1.12`;
  `docs/validation/issue-128/README.md` at commit b3a5fd66
