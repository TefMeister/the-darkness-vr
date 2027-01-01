Zones shaped with nodes and the grip animation zone (src/vr_zone_shapes_logic.h, the shaped-zone question in
src/vr_gun_parts.cpp; DRK-039, Enhanced VR Presence step E), tested on the shipped files with the shape maths lifted
whole from Enhanced VR Presence (src/evp_half_shapes.h). No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_gun_parts.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2027-01-01).
What it holds:
  - the reader follows the shared half's ReadShape rule for rule: 32 nodes, 2 mm the thinnest, 3 cm when no thickness is
    said, a link to a node that is not there dropped, the gun's own list over "default"'s whole, a half-written file nothing;
  - a row's own x y z r "on" are never read out of its nodes (RowOwn), and a row with nothing nested reads letter for letter;
  - A ROW WITH NO NODES BEHAVES AS IT ALWAYS DID: today's sum (distance to the middle against the reach) is written out
    again and held against the dock at some 15,000 points on the three zones, against the lifted maths (one ball of the
    reach), and against the dock with that ball handed over as the row's nodes: the same verdict every time;
  - a stretched zone takes a hand 7 cm along it where a ball of the same thickness does not; a 3D star;
  - the hand coming onto a row: which row, and its depth 0 / 0.3 / 0.5 / 1 in an animation zone; the app's walk in;
  - the state file's six keys per row.
Not covered here: the link's reading of zones.json in the running game, the shift of the drawn hand by a row's near-<row>
keys, the fingers' "ready at <spot>" files, and the real window's nodes reaching the game: that is the run
(build-scripts/dk_shapes.py and Enhanced VR Presence's tools/live_darkness_shape.py).
