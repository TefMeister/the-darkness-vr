The Darkness heads bending away from the hands (src/vr_heads_logic.cpp, DRK-022), tested on the shipped file.
No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_heads_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-02).
The test checks the rules only (who is pushed, how far, the taper to the root, the spring). Where vr_heads.cpp
writes the push (since port b068: onto the shader's bone numbers, right after the game's palette writer) and how
it tells a head's palette is not covered here: that is for the first run (heads.* readouts).
