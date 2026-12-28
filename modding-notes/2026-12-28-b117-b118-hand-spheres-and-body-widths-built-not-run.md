# 2026-12-28: ports b117 and b118: the app's hand spheres and the body's widths, built, not run (DRK-039)

Build PC, Fable, /pd, **the game not launched** (another window held the game slot). Tefa: *"please work on bringing full
functionality of EVP to the darkness"*.

## What was made

| Build | What | Files | Proven |
| --- | --- | --- | --- |
| b117 (`build-test-b117`) | the Spheres tab's hand spheres: `handzones.json` read, each sphere one more shape of its arm, the other hand's fingers bend out of it; the state says `handzones` and lists `spheres` | `vr_spheres_logic.*`, `vr_spheres.cpp`, `vr_fingers_logic.*` (`Hand::extra`, `kWithSphere` 1000), `fingermath.h` (Village's newer copy, whole), `vr_evp_link.cpp` | `[compile-verified 2026-12-28]` `[verified-numerically 2026-12-28, tests/spheres 38]` |
| b118 (`build-test-b118`) | b117 + the Body tab's widths (upper arm, forearm, thigh, shin) and hand size from `body.json`; the state lists `body`; the app's `TabBody.cs` no longer Village-only | `vr_body_logic.*`, `vr_body.cpp` (`dklimbs`, `limbs.*`), `vr_json_mini.h` (the file reader, shared), `vr_hand_poser_link.cpp` (the call in AfterIk) | `[compile-verified 2026-12-28]` `[verified-numerically 2026-12-28, tests/body 21]` |

All 30 test folders pass (`tests/run_all.py`). The app: built, self-test 164 of 164. Installed stays **b116**; both new
builds are test copies cloned from it. `dk_evp_start.bat` still starts `build-test-b098`: it moves to b118 after the run.

## What is NOT known until a run `[hypothesis]` each

- Whether the game's composer takes a bone local that is scaled (b118's own read-back says: `limbs.left_hand` against
  `limbs.want_left_hand`).
- Which end of each sphere axis is "+" on each hand (`spheres.l_x .. r_z`).
- Whether the legs seen in the headset belong to the skeleton instance that is written.

## The runs (FLAT, the simulator; the commands and what each outcome means are on the board's two rows)

`dk_spheres.py` and `dk_limbs.py` in `dev-archive/build-scripts`, each `put` / `check` / `clear`, PASS / FAIL per line.

## Two things met on the way

- The port already had a `dkbody` namespace and `body.*` values (the body's turn, `vr_body_turn.cpp`): the linker said
  so. The new piece is `dklimbs` / `limbs.*`. The rename by one sweep also renamed the file's NAME in the code
  (`body.json`): seen by reading the result and put back before the build that was kept.
- Village's Spheres tab tilts a sphere's line about the joint's x, which is the bone's own line on a finger: TILT
  probably does nothing there until TURN is set `[inferred-static, not run]`. Filed for Village.

What is left for the whole app, sized: `engine-research/2026-12-28-body-length-and-timings-plan.md`.
