The HUD panel's heading in the room (src/vr_hud_anchor.cpp, DRK-020), tested on the shipped file. No game, no SDK.
Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_hud_anchor.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-01: 17 of 17; the follow mode added).
