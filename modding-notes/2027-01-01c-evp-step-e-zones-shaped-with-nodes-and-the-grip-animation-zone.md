# Zones shaped with nodes, the grip animation zone and the spot "free" on The Darkness (DRK-039, Enhanced VR Presence step E, test copy b156)

2027-01-01, Build PC, Fable, /pd then the pretend headset (session alone). Tefa, the same day: *"shape it how i want to, make a 3d star
if i wanted to shape it with nodes that can be added or removed. same shaping tech would be great for all zones we use in all games"*;
*"a zone i can shape on the moving part as well and that zone to be different from the grip zone - it's centre would always be in the
middle of the moving part ... once it reaches the outer edge of - lets call it grip animation zone for now - it gracefully and naturally
gets placed on the slide"*; and *"even in no zone is a zone on it's own"*.

Village took this in the afternoon (its note `2027-01-01c` in visceral-re8-vr); this is the same lift for the port, which stays on its
OWN copy of the link (nothing of Enhanced VR Presence's `gamehalf/` but the one shapes header is in the port).

## What was built

| Piece | File | What it is |
|---|---|---|
| The maths | `src/evp_half_shapes.h` | Enhanced VR Presence's file, copied WHOLE (head 1029450), one line on top. Never edited here. |
| The reader, the place, "coming onto a row", the state's piece | `src/vr_zone_shapes_logic.h` | pure, header only. `ReadShape` follows the half's rule for rule on the port's own `vr_json_mini.h`. |
| "Is the hand inside" | `src/vr_gun_parts.h / .cpp` | `In::shaped` + `In::holds`: a row with nodes asks its shape; a row with none runs the sum it always ran (one `if`). `Out::inside`. |
| The link | `src/vr_zones_link.cpp` | hands each row's two shapes to the dock (`ApplyShapes`); a row's own x y z r "on" are read with everything nested blanked (`RowOwn`). |
| The approach | `src/vr_one_gun.cpp / .h` | the grip animation zone: a free left hand's depth in a row's shape plays `near-<row>`; the app's HAND APPROACH; readouts `near.*`, `shape.*`. |
| The app's words | `src/vr_evp_link.cpp` | evp.json `"move": "near-<row>"` + `"near_dir"`; tracks.json `near-grip / near-part / near-well`; six keys per row in the state. |
| The fingers | `src/vr_gun_poses.cpp` | a left hand in no zone is the spot **"free"**; one coming onto a row with an approach is **"ready at <spot>"**. |
| The number test | `tests/zone_shapes/` | 55 checks. |
| The run | `build-scripts/dk_shapes.py` | 33 checks on the pretend headset, the app's words with no app. |

## How it works (for whoever tunes it)

- **zones.json**, beside a row's x y z r (metres, +x the gun's LEFT, y up, z forward): `"nodes"` + `"links"` = the grip zone's shape about
  the row's middle; `"anim"` + `"anim_links"` = the grip animation zone. The gun's own list replaces "default"'s whole. At most 32 nodes,
  2 mm the thinnest, 3 cm when no thickness is said. The row keeps its own name as its key (`grip`, `part`, `well`).
- **A row with nodes:** the left controller is inside when the shape holds it. Everything else is as it was: the hand docks on the row's
  MIDDLE, of two rows the nearer middle wins, the distance said is to the middle.
- **The grip animation zone** is measured about the middle of the row's PART: for the slide's row (and a pump's front grip) that is where
  the port places the part BEFORE zones.json's own x y z (the model's place, or the pistols' built-in spot), so tuning the grip zone does
  not move it; a locked slide takes it back with it. The other rows have no part: about their own middle. A free left hand inside it is
  `near.depth` deep, 0 at the edge and 1 in the middle. A row with no animation zone: the same depth in its grip zone (its nodes, or its reach).
- **What the depth does:** tracks.json `near-<row>` (the app's HAND APPROACH writes it) is read at depth x its steps and shifts and turns
  the DRAWN hand; the fingers take `<gun> @ ready at <spot>` and its `@ <frame>` key files, falling back on the free hand's files. A row
  with no such move: nothing moves and the spot stays "free". This runs last of everything that places the hand, and only on a hand that is
  not docked.
- **The app's HAND APPROACH** (`"zone"`, `"move": "near-<row>"`, `"step"`, `"near_dir"`): the hand stands on the line from the shape's
  edge to its middle from the side said, the slider walks it in, the keys are added. It is held there like a docked hand (nothing pushes it).
- **The state file**, per row, the shared half's spelling: `nodes` (1 = the plain sphere), `anim`, `at` (where the row stands from its
  part's middle when `onpart`, else from the right hand), `onpart`, `spot`, `side` ("l"). `at` is the sign the window goes by: an older
  port says none of the six, and the window draws no picture for it.
- Switch: `near.on` (`DK_VR_NEAR=0`) takes the approach away; a zones.json with no nodes takes the shapes away.

## Where the port keeps its own rule (the shared half's beside it)

1. **Which point of the hand:** the left CONTROLLER's point, for the dock and the depth alike. The half measures the hand the game gives it.
2. **"ready at <spot>" only for a row that HAS a `near-<row>` move** (or under the app's walking hand). The half says it for every row; here
   a row without an approach keeps "free", so a free-hand pose is not dropped near a zone nobody keyed. Village's rule.
3. **A hand coming in falls back on the free hand's files** when no "ready at" file exists. The half tries only the two "ready at" names.
4. **The well's own rules stay on the row's r:** a magazine leaves by a pull down, B catches within 2.5 reaches. Loose ammunition going in
   on reach does ask the shape.
5. **Nearest zone:** by the zones' middles. That IS the half's rule; nothing differs (Village's differs).

## Proven

- `[verified-numerically 2027-01-01]` `tests/zone_shapes`, 55 checks; all 36 of the port's number tests pass. Today's sum (distance to the
  middle against the reach) is written out again and held against the dock, against the lifted maths (one ball of the reach), and against
  the dock with that ball handed over as nodes, at 14,930 points on the three zones: the same verdict at every one.
- `[compile-verified 2027-01-01]` the game program builds, errorlevel 0. Test copy `build-test-b156` = b155 with only
  `darknessrecomp.exe` changed (66f07900ab10); saved as `DRK-039/v0.1.0-b094`; NOT installed (the Desktop icon stays on b153).
- `[verified-live 2027-01-01, pretend headset, NY3_Mansion, the 1911, n=2 full passes]` `dk_shapes.py` 33 of 33: the six keys per row;
  "free" away from the gun; a 2 cm row docks a hand in its middle and not one 7 cm along the barrel; with two linked nodes 16 cm apart the
  row's own place does not move, the hand 7 cm along the barrel DOCKS, one 7 cm to the side does not; a free hand 7 / 5 / 0 cm from the
  slide's place in a 10 cm animation zone is 0.30 / 0.50 / 1.00 deep, docked on nothing; with a `near-part` move the drawn hand is shifted
  half the last key (0.39 of 0.39 units) half way in and nothing at the edge, its spot "ready at slide"; the app's walk at frame 0 / 30 / 60
  is 3.94 / 1.97 / 0.00 units out from the gun's left and 3.94 from ahead; with no animation zone the walk is in the tube (3.94 ahead,
  0.79 from the side); everything taken away again: the plain sphere docks as before.
- `[verified-live 2027-01-01, n=1]` the REAL window on the running port (`enhanced-vr-presence/tools/live_darkness_shape.py`) 8 of 8: ADD
  NODE twice reaches the game and "the game has it", the picture draws both shapes, every node removed again; the copy's zones.json back
  to its hash. `dk_moves.py` (the moves of 2026-12-22) still all pass on b156, n=1.
- NOT seen: any of it in the headset; a gun other than the 1911; a pump's front grip as the row on a part; a key that TURNS the coming
  hand (built, only a shift was run); the "ready at" finger files (the spot word was read, no pose file was made).

## Traps

- **The first pistol drops out of the hand within a minute of the level start** (F-364): the first full run failed 23 of 33 with an empty
  zone list. `dk_evp_gun.py 1 20` again before every run; the state file's `gun` is the thing to look at first.
- **`near` is a Windows macro**: a variable of that name does not compile in the game program (the shapes header says so on its line 19).
- **A value the pose picker sets shows a quarter second later** (five looks a second): a live test waits for `lspot`, it does not read it at once.
- **`dk_shapes.py` holds both controllers itself** (as `dk_parts.py`): no `puppet.py` beside it.

## What this leaves

Nothing more to build for Enhanced VR Presence on the main three before 21 January: what is left is Tefa's, the hand poses (and, with
them, his look at how a coming hand feels: the shift follows the depth at once, with no ease in time).
