Where a gun's spare rounds are and what a fresh magazine does to them (src/vr_reserve_logic.h, DRK-069). No game, no SDK.
Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_reload_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-26).
