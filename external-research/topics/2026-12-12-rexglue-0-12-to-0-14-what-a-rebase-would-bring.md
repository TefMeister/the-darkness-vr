# ReXGlue SDK v0.12.0 to v0.14.0: what a rebase from our v0.10.0 would bring and cost; the quit-crash issue #525 is closed

**Status:** 🆕 new · **Priority:** medium. Our port is built on rexglue-sdk **v0.10.0** plus our patches (board,
2026-09-27). Since the last pass (2026-11-21, v0.11.0 stable) the SDK has made four stable releases: **v0.12.0**
(11-28), **v0.13.0** (12-04), **v0.13.1** (12-05, macOS packaging only) and **v0.14.0** (12-09), plus nightlies to
12-12. Nothing in them is about VR or stereo. All `[reported 2026-12-12, the release notes and the issue page]`.

## What is in them that touches this project

**Picture fixes that could explain odd visuals (worth a look before chasing a VR cause):**

- v0.12.0 (#586): unclipped draws now have their screen extent estimated on the CPU by default (as Xenia does), so an
  unclipped clear can no longer wipe another render target's memory; without it, one game showed a black screen.
- v0.13.0: back faces get their own stencil reference on D3D12; transcendental shader results are rounded like the
  console's; integer texture fetches are scaled to the console's range.
- v0.14.0: blend factors applied to MIN and MAX blending, constant-alpha blending fixed on D3D12, a 64-bit clear and a
  16_16 render-target unpack fixed, gamma decoded when an 8-bit target is copied into a gamma one.

**Waits and threads (bear on the stalls and the clock work in the dossier):**

- v0.13.0: a timed wait now backs off between polls instead of sleeping its whole timeout; a waiting writer is woken
  when a read lock is released; event, mutant, semaphore, timer and thread-suspend results match the console; the
  GPU backend may act during a memory wait (`WAIT_REG_MEM`).

**Input and the window:**

- v0.13.0/v0.14.0: `hid.background_input` keeps pad input while the window does not have focus (the old names
  `hid.sdl.background_events` and, earlier, the flat names are retired or aliased). The board's old row about
  `input_background_events` would need the new name after a rebase.
- v0.14.0: the window is sized from the window-size setting in every window state.

**Game files without touching them (v0.14.0):** `title.game_vfs_overlay` lays a host folder over `game:` and its files
win over the game's; `title.game_vfs_write_overlay` keeps the game's writes in a separate folder. A clean way to ship
changed data files (our own textures, configs) beside an untouched game copy `[inferred-static]`.

**Issue #525 (heap corruption on exit when the title quits itself; our b027 dumps, topic 2026-11-14):** a maintainer
asked on 2026-11-25 whether it still happens on the development branch; it was **closed as completed on 2026-12-05**
with no linked fix commit on the issue page. So it is probably fixed somewhere in v0.12 to v0.13, but which change did
it is not named `[inferred-static]`.

## What a rebase would cost

- **Breaking changes in v0.13.0 and v0.14.0**, each with migration steps in its notes: settings API changes, retired
  setting names (a value set under an old name is ignored with a warning, so a config could silently lose a setting),
  interface version bumps (`IInputSystem` 4 to 9, `IUISystem`, `IFileSystem`), thread-suspend call changes, and new
  exit codes (a command-line error now returns 64, a held instance lock 75, both 1 before).
- **Windows builds now need Clang 22 or newer** (v0.14.0).
- Our own SDK patches would have to be carried across four versions.

## Next step

No rebase now: the hands and body work is running on a known build. Keep this list for the day a visual fault looks
like a blend, stencil or clear fault, or the quit crash comes back on the current build: then a rebase onto v0.14.0
(with the setting-name check first) is the candidate fix.

## Sources

- ReXGlue SDK developers, releases v0.12.0, v0.13.0, v0.13.1, v0.14.0 and their contributors (among them
  WizardOfWor1969 for #586, dwreckgg, gtguerreiro-max, Tzeentchnet, Graine25) — https://github.com/rexglue/rexglue-sdk/releases
- ReXGlue SDK pull request #586 — https://github.com/rexglue/rexglue-sdk/pull/586
- ReXGlue SDK issue #525 — https://github.com/rexglue/rexglue-sdk/issues/525
