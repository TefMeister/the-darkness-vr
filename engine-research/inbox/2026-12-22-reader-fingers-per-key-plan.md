# Plan: finger poses per key on a part's move (DRK-039 "Moves", after port b088)

From: the background reader, 2026-12-22. Read only: nothing was built, run or changed.
Read at: the-darkness-vr `1e75af7`, enhanced-vr-presence `12140a2`, visceral-re8-vr `4643dc4`. Line numbers are from those.
Port paths are under `dev-archive/port-project/`, app paths under `enhanced-vr-presence/app/`.

## The answer in short

- Pistol slide: the port alone is enough. The app already writes the key files there.
- Pump: one name differs ("pump" against "front grip"). An app change or an alias in the port is needed.
- Magazine ("mag-pull"): an app change is unavoidable. The app has no spot name for it.
- The best app change is small and fixes all of them: the game names the spot in `"partmoves"`, the app uses it.
- The blend must be done on the game thread, not in the 0.2 s file thread, and must go around today's 0.12 s ease.

## What the app writes (read)

- Folder: `reframework/data/hand_poser/guns/` in the game folder (TabPoses.cs 161). The port reads the same one (vr_gun_poses.cpp 46-56).
- Frame 0: `<gunname> @ <spot>.json`. Key at frame N: `<gunname> @ <spot> @ N.json`, N a whole number 1..60 (PartMoves.cs 102).
  Example: `the pistol (1911) @ slide @ 30.json`.
- `<gunname>` is `"gunname"` from evp_state.json. `<spot>` is `PoseMoveSpot` (PartMoves.cs 92-98):
  - move `mag-insert` -> "magazine in hand"
  - move `near-<row>` (HAND APPROACH) -> "ready at ..."
  - else by row: `part` -> "slide", `slide-left` -> "slide from the left", `grip` -> "front grip", **anything else -> ""**
- `PoseKeyed` (PartMoves.cs 100) needs all of: the app's own hand hold on (`link.Puppet`), a move on the slider
  (`link.Move`), `"lspot"` in evp_state.json not empty, and `"lspot"` equal to `PoseMoveSpot`, letter for letter.
- Keyed and on a key: the sliders write the key's file. Keyed and between keys: no target, nothing is written (TabPoses.cs 179).
- NOT keyed: the sliders write `<gun> @ <lspot>` whatever frame the slider is on (TabPoses.cs 180).
- REMOVE KEY moves the key's file into `guns/removed/` (PartMoves.cs 104-115), only when `PoseMoveSpot` is not "".
- A new key starts from the fingers as drawn (`"lj"`) and writes all 15 joints (TabPoses.cs 206-255).

### So, for the magazine today

- Row `well`, move `mag-pull`: `PoseMoveSpot` is "", so `PoseKeyed` is false.
- The app never makes a per-key file for it. (The name rule would give `<gun> @  @ 30`, but that code is not reached.)
- **Hazard in b088 now:** fingers tuned at any frame of the magazine's pull are written to `<gun> @ magazine.json`, the
  spot's one file. The pump does the same with `<gun> @ pump.json`.
- Renaming the port's move to `mag-insert` is not a way out. The app then treats it as Village's reload: it watches `"mag"`
  and sends "take" again and again (MainWindow.cs 518-520), and the turn buttons stop (PartMoves.cs 27, 83).

## Where the port's names differ from the app's

| Row | Port's `lspot` (vr_gun_table.cpp label) | App expects | Result |
|---|---|---|---|
| part | "slide" (3 pistols, 27/30/33) | "slide" | match |
| part | "bolt", "cocking handle", "charging handle" | "slide" | differ, but these zones are not live: the hand cannot dock there yet |
| part or well, gun not in the table | "part" / "well" (vr_gun_poses.cpp 124 falls back to the row key) | "slide" / "" | differ |
| grip | "pump" (combat shotgun, 53) | "front grip" | differ |
| grip | "front grip", "grip handle" | "front grip" | no move on these rows, so no keys |
| well | "magazine" (3 pistols) | "" | the app has no word |

- Move names: `rack` is shared. `mag-pull` is the port's own; Village has `mag-insert`, which runs the other way.
- Angles: the port's files are its own angle form (vr_gun_poses.h 9-11). Village's pose files must not be copied over.
- The port does not write `lspot_at` or answer `show_spot`. The app's spot list is Village-only (TabSpots.cs 104), so nothing breaks.
- HAND APPROACH (`near-part`, `near-grip`): the port takes it as a hold key (kMoveSaid) and has no "ready at" spots. Leave it out of this job.

## The change plan

### A. The app (small, all rows at once)

1. `Link.cs` 30-32: `PartMoveSeen` gets `Spot` (null = not said).
2. `Link.cs` 332-334: read an optional `"spot"` from each `"partmoves"` row.
3. `PartMoves.cs` 92-98: after the `mag-insert` and approach lines, before the `switch`: find the entry in `state.PartMoves`
   with Row = `link.Zone` and Move = `link.Move`; if its `Spot` is not empty, return it.
   Search the list directly: `PartMoveOfRow` answers null in the VR face.
4. `Program.cs` near 395-398 (self-test): a Darkness state with `"spot":"magazine"` is read; one without gives null.
5. Village sends no `"spot"`, so it stays as it is.

### B. `src/vr_one_gun.h` / `.cpp`: say which key frames and which zone

1. `.h` 56-68, `PartNow`: add `int zone` (the dkparts zone of the move, -1 = none). Fill it in `PartGet`, `.cpp` 414-420, from `g_part_zone`.
2. `.h` after 55, `.cpp` after 384: `int TrackKeys(int which, int* at, int max);` = the key frames of `g_track[which]`,
   rounded, under `g_mu`. (Village: `puppet::track_keys`, puppet.cpp 466.)
3. Nothing in `DockStep` changes. Its move block (548-636) already leaves which / zone / frame ready.
4. The file is at 762 lines, near the 800 soft limit. Keep the rest out of it.

### C. New `src/vr_pose_keys_logic.{h,cpp}`: the pure blend, with its own test

1. Data: `KeyPose { int at; std::map<int, std::array<float,3>> joints; }`, sorted; frame 0 = the spot's own file.
2. `Blend(keys, frame, out, &lo, &hi, &k)`, Village's rules (handpose.cpp 266-304 and 329):
   - lo = last posed key at or below the frame; hi = first posed key at or above it
   - a key with no pose file is skipped (it keys the hand's place only)
   - nothing below: use hi. Nothing above: stay on lo.
   - a joint in only one of the two files is taken from that file
3. Blend each joint as a turn (slerp), not angle by angle. **Order:** the port's joints are `Rz * Ry * Rx`
   (vr_hand_poser_link.cpp 185). Do NOT reuse `dkmove::EulerDeg`: that is `qy * qx * qz`, for the hand's turn.
4. Add the file to `CMakeLists.txt` after line 38. Test in `tests/pose_keys/`: ends, middle, one missing file, no frame-0
   file, a one-sided joint, two angle triples for the same turn, and past 180 degrees.

### D. `src/vr_gun_poses.cpp`: find and read the key files (file thread, 0.2 s as now)

1. 118-125: also remember the docked zone number, not only its label.
2. After 125: `dkgun::PartGet`. The move of the docked zone: slide with `rack_row_part`, or grip with `rack_row_grip` ->
   `kMoveRack`; well with `mag_row_well` -> `kMoveMag`; else none. Take it from the ZONE, not from `pn.which`: the files
   are then in memory before a pull starts. A quick rack can be over inside one 0.2 s poll.
3. 137-147: for each key frame N > 0 from `TrackKeys`, `Pick` with the single name `gun + " @ " + left_spot + " @ " + N`
   into a `std::map<int, Taken>`. Drop entries whose key, gun or spot is gone. No "any gun" form for N > 0 (as Village).
4. 148: hand over the base map as now, plus the left hand's key set (move, zone, frame-0 joints, key joints).
5. 153, `lpose`: while the move is live, the name of the lower file in use (Village does the same).
6. Log one line when the number of key poses changes; bridge readouts `poses.keys`, `poses.key_lo`, `poses.key_hi`, `poses.key_k`.

### E. `src/vr_hand_poser_link.{h,cpp}`: blend at the frame, every solve

1. `.h` 37, `.cpp` 512-515: `SetFilePoses` also takes the left hand's key set (empty = none).
2. `.cpp` 532-536, `LinkStep`: call `dkgun::PartGet` BEFORE taking this file's `g_mu`. No two locks are then ever held together.
   `DockStep` runs in the same hook just before (vr_hand_ik.cpp 388, then 438), so the frame is this solve's own.
3. 547-551: build one target map first. Start from `g_file_held`. If the live move and zone are the key set's, put
   `Blend(...)` over the left hand's joints. Loop over the target map, and use it for the clean-up on line 550 too.
4. 561-565, **the one that will bite**: today any changed target restarts the 0.12 s ease from what is shown. A target that
   changes every solve restarts it every solve at t = 0, so the fingers never move until the part stops. While the same
   move was live last solve too: set `to` only, leave `from` and `at`. Entering or leaving a move eases as now.
5. Hand Poser's own holds (574-577) still win, unchanged.

### F. `src/vr_evp_link.cpp`: say the spot

1. 219-226 `MovesJson`: each row gets `"spot"`: exactly the text the pose thread writes as `lspot`. One shared helper for
   both (label, or the row key when the label is empty), so they can never drift. `one[160]` needs to grow.
2. `head[260]` and the rest stay.

### G. If the app must stay untouched for now

- The pistol slide works with C, D and E alone.
- Pump: report `lspot` as "front grip" and read `@ front grip` first, `@ pump` second. Old `@ pump` files keep working.
- Magazine: cannot be done.

### H. Order and the proof

1. C with its test. 2. B, D, E: compile. 3. A and F, the app's self-test.
4. `dev-archive/build-scripts/dk_moves.py`, a new group on the 1911's slide: two hand-made files (`@ slide`, `@ slide @ 60`)
   with one joint far apart; step 0, 30, 60. Check `"lj"` at each; at 30 it must be between the two. Then step quickly
   through 0..60 and read `lj` on the way: it must move during the sweep (this catches E4). Then `@ magazine @ 60`.
5. Use a throwaway test folder or put any real pose files back afterwards.

## Risks

1. The ease restart (E4). Highest. It looks fine on a still slider and fails only in motion.
2. Angle order (C3). The port's own order is marked "GUESS" in its source (185). The blend is right for what is drawn as
   long as it uses the same order as `EulerToRows`.
3. In play only the pistol slide is keyed: a real pull sets the move only for the slide (vr_one_gun.cpp 571). Pump and
   magazine fingers will show with the app's slider only, until a real pull drives them.
4. Fingers already tuned on the magazine or pump on b088 sit in the frame-0 file, whichever frame they were tuned at.
   Look at those files before calling the first result wrong.
5. Editing a pose is seen up to 0.2 s later (the file poll), and evp_state.json lags about 0.25 s. The slider is not affected.
6. Side finding, not part of this job: `RackZone` (vr_one_gun.cpp 388-392) asks "does the gun have this part", not "is it
   live". So the SMG and the long guns with a bolt or handle offer "Bolt rack" / "Slide rack" in the app, but the hand
   cannot dock there (482, 501) and the move does nothing.

## Read, and inferred

**Read in the source:** every file name, spot name, line number and rule above; the app's four conditions; Village's blend rules;
the ease code; the order of `DockStep` and `AfterIk`.

**Inferred, not run** `[inferred-static 2026-12-22]`: that the fingers stand still under a moving target (E4, from reading the
ease); that the lock order is safe; that a quick rack can beat the 0.2 s poll; that the non-live rows do nothing in the app;
that Village is unchanged by A. The game was not run and no pose files in the game folder were looked at.
