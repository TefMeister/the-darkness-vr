Enhanced VR Presence's Body tab on the port, the rules (src/vr_body_logic.cpp, DRK-039), tested on the shipped file.
No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_body_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-28).
The test checks the rules only: body.json read as Village reads it (which part takes which number, the 50 percent
limit, a half-written file refused), the scale across a line and its inverse, and an arm composed the engine's way
(each bone turned about its bind pivot): a thicker upper arm and a thinner forearm leave the elbow, the wrist, the
hand and the gun where they were; a bigger hand grows about the wrist and the gun keeps its own size.
Not covered here: Jackie's real bones and whether the game's composer takes a local that is not a pure turn
(src/vr_body.cpp reads the result back: limbs.left_hand / limbs.right_hand say the hand bones' size as drawn).
