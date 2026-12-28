Enhanced VR Presence's Body tab on the port, the rules (src/vr_body_logic.cpp, DRK-039), tested on the shipped file.
No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_body_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-28; 32 lines since build 2).
The test checks the rules only: body.json read as Village reads it (which part takes which number, the 50 percent
limit, a half-written file refused), the scale across and along a line and its inverse, and an arm composed the engine's
way (each bone turned about its bind pivot): a thicker upper arm and a thinner forearm leave the elbow, the wrist, the
hand and the gun where they were; a bigger hand grows about the wrist and the gun keeps its own size.
Build 2, the arm's lengths: a small solve that measures the arm the way the game's does is told a longer arm, the bones
are stretched after it, and the grip point has to be on the controller; THE CONTROL, not told, has to miss.
Not covered here: the game's own solve and the hooks round it. tests/body_game runs those (it needs the build folder).
