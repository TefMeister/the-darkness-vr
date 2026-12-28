Enhanced VR Presence's Timings tab on the port, the rules (src/vr_shot_clock_logic.cpp, DRK-039), tested on the shipped file.
No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_shot_clock_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-28).
The test checks the rules only: kick.json read as Village reads it, straight lines between keys, the shot's clock, FIRE
armed / held / let go / slow, a burst (the second shot does not snap the gun home), the kick laid on the gun and taken
off again for the shot's line. Not covered here: the picture, and whether the game's own animation moves the slide too.
