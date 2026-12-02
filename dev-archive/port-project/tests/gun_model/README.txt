The pistol's moving parts as seen (src/vr_gun_model_logic.cpp: the slide back, the magazine dropping, half way in,
home, and the magazine in the left hand; DRK-015), tested on the shipped file. No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_gun_model_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-02).
The test checks the rules and the matrix arithmetic only. That the game's bone table is where vr_gun_model.cpp
writes, and that the pistol in the running game has the file's 5 bones, is for the first run (gunmodel.* readouts).
