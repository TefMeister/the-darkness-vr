# 2026-12-22 (d): the fingers per key of a move (port b092, built, NOT run)

`[ID DRK-039]`. /pd, Fable (the row asked for Opus), no game running: Village held the game slot all session.
**The game was not launched and nothing here has been run.** Built from the reader's plan
(`engine-research/inbox/2026-12-22-reader-fingers-per-key-plan.md`, folded in here and removed from the inbox).

## 1. What it does

With the left hand on a part that has a move (the slide's rack, a pump, the magazine's pull), the fingers are no longer
one pose for the whole move. The app's Hand poses tab already writes one pose file per key of the move
(`<gun> @ <spot> @ <frame>.json`; frame 0 is the spot's own file `<gun> @ <spot>.json`). The port now reads those files
and, on every hand solve, shows the two either side of the frame blended. A real pull of the slide in the headset reads
the same keys by how far it is pulled, exactly as the hand's place does since b088.

## 2. The plan's claims, checked in the source before building

| claim | found |
|---|---|
| the finger joints' angle order is `Rz Ry Rx`, not the hand's `qy qx qz` | true (`EulerToRows`); the blend uses it and the number test checks it against a matrix built separately `[verified-numerically 2026-12-22]` |
| the 0.12 s ease restarts whenever its target changes | true in the code. **One correction to "the fingers never move until the part stops":** that holds for a REAL pull (the frame changes at every solve). Under the app's slider the frame changes every 50 ms (the port's poll of `evp.json`), so the fingers would have trailed a degree or more behind, not stood still `[inferred-static 2026-12-22]`. Same fix either way |
| `DockStep` runs before `AfterIk` in the same hook, so the frame is this solve's own | true (`vr_hand_ik.cpp` 388, then 438) |
| the app has no spot word for the magazine or a pump | true (`PartMoves.cs` `PoseMoveSpot`): without the app change a pose tuned anywhere on the magazine's pull lands in the one file `<gun> @ magazine.json` |
| Village's blend rules (lower / upper posed key, a key with no file skipped, a one-sided joint taken whole) | true (`handpose.cpp`, rebuild 2), copied |

## 3. What was built

- **`src/vr_pose_keys_logic.{h,cpp}` (new, pure):** `Blend` (which two files, the share, each joint blended as a turn the
  short way round), `QuatOf` / `EulerOf` in the writer's order, and `EaseStep` (the ease's one step, with the rule that
  inside one move a changed target moves only the END of the ease). `tests/pose_keys/`: **28 of 28**
  `[verified-numerically 2026-12-22]`, including the old rule shown standing still under a moving target.
- **`vr_one_gun.{h,cpp}`:** `PartNow.zone`; `TrackKeys` (a move's key frames). `DockStep` untouched.
- **`vr_gun_poses.cpp`:** `SpotOf(zone)` is now the one source of the hand's spot word; for the docked zone's move it
  reads `<gun> @ <spot> @ N` for every key frame N > 0 (by the ZONE, so the files are in memory before a pull starts)
  and hands the set to the writer. Readout `poses.keys`; `lpose` names the lower key's file inside a move.
- **`vr_hand_poser_link.cpp`:** the part's state is asked before the file's own lock (never two locks together); the
  target map = the files' joints with the keys' blend over the left hand's while that move is live; the ease goes
  through `EaseStep`. Readouts `poses.key_lo`, `poses.key_hi`, `poses.key_k`, `poses.key_lag` (degrees the keyed
  fingers are behind their target: 0 once the ease into a move is over), `poses.key_solves`.
- **`vr_evp_link.cpp`:** each `partmoves` row says `"spot"`, from the same `SpotOf`.
- **The app (enhanced-vr-presence):** `PartMoveSeen.Spot`, read in `Link.cs`; `PoseMoveSpot` takes a row's own spot when
  the game says one. Village says none and is unchanged. Self-test 164 lines, 0 FAIL, one new line.
- **`dk_moves.py`:** a new group 6 (the app gone is now 7): two hand-made pose files a move apart, the joint read at
  frame 0 / 30 / 60, then THE MOVING SWEEP (the slider run end to end without a stop, `poses.key_lag` and the joint as
  drawn looked at 8 times on the way), then the magazine's pull. Finger collision is switched off for the group and
  put back; any real pose file it writes over is put back.
- **Port b092** = `build-test-b092` (cloned from b091 with the fresh program) `[compile-verified 2026-12-22]`. The
  Desktop icon and `build-home-xr` still start b091.

## 4. NOT established

- Nothing was run: not the blend in the game, not the new group of `dk_moves.py` (it only parses), not the app's
  two-line read against the port's real state file.
- The joint the test curls (`L_IndexF2`, its z) is assumed to read back in `"lj"` as written when finger collision is
  off. If frame 0 does not read 10 degrees, suspect the test's joint before the blend.
- A real pull in the headset (the case the ease fault would have frozen) is covered only by the number test.
- `vr_one_gun.cpp` is one line over the 800-line soft limit.

## 5. The run (for /lm; the game slot must be free)

1. `dk_place.py` FIRST, on `build-test-b092`; the robot's hands only AFTER the level is live; the pistol asked for
   twice (F-364); then `python dk_moves.py C:/NonSteam/the-darkness/build-test-b092`.
2. What each failing line of group 6 means:
   - "names ... each move's spot": the state file has no `"spot"`: `MovesJson` / `SpotOf`.
   - "poses.keys": the key file was not read: its name (`gunname`, the spot, the frame) or the track's keys (`TrackKeys`).
   - a still frame wrong, `poses.key_lo` / `key_hi` right: the joint or the angle order; lo / hi wrong: `Blend`'s list.
   - "WHILE MOVING ... behind": the ease rule (`same_move`); this is the fault the plan warned of.
3. All pass: `dk_clone.py` to `build-home-xr-b092`, save the build, the Desktop script to b092, and rebuild the app in
   the live root (pull first) so the real app has the spot read; then Tefa's look at the monitor grows by one check:
   fingers tuned on two keys of the slide blend along the pull.
