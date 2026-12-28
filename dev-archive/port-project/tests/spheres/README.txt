The zone spheres of Enhanced VR Presence's Spheres tab on the port's bones (src/vr_spheres_logic.cpp, and the added
spheres in src/vr_fingers_logic.cpp, DRK-039), tested on the shipped files. No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_spheres_logic.cpp ../../src/vr_fingers_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-28).
The test checks the rules only: handzones.json read as Village reads it (limits, nodes, a half-written file refused),
a sphere's own axes built from the hand's shape, its place, length, turn and tilt, the other hand's fingers meeting
it (and its own hand's not), the switch, the world-to-room sum against vr_hand_ik's own, the state file's piece.
2026-12-28, build 2: gunshapes.json read as Village reads it, a shape's place on the gun in the hand and on its moving
parts, the gun's drawn size, the fingers meeting the shapes by name, the state file's gunshapes piece.
2026-12-28, build 3: solids.json read as Village reads it, the app's fifteen body parts, a shape's place on a part, the push
out of the deepest shape, a world shape's place (the hands' own sum) and its keeping between runs, the state's solids piece.
Not covered here: the file's reading in the running game, the joints, and whether each slider moves a sphere the way
its label says on Jackie's hand (the signs spheres.l_x .. r_z): that is for the run and for Tefa's look.
