The Darkness heads bending away from the hands (src/vr_heads_logic.cpp, DRK-022), tested on the shipped file.
No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_heads_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-02).
The test checks the rules only (who is pushed, how far, the taper to the root, the spring). That the game's bone table
is where vr_heads.cpp writes, and that the heads are what the tentacle system hands to the engine, is for the first
run (heads.* readouts).
