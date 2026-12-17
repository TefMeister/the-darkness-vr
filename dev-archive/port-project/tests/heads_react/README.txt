A touched Darkness head's colour, look and hiss (src/vr_heads_react_logic.cpp, DRK-044 / DRK-045), tested on the
shipped file. No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_heads_react_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-17).
The test checks the rules only (touch or hit by the closing speed, one hiss a hit, the rest time, the fades, the turn
to the eyes). How the colour reaches the picture and how the game's own hiss is started (vr_heads.cpp,
vr_heads_react.cpp) is for the run.
