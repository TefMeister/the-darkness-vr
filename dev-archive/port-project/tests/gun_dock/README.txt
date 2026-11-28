The left-hand dock (src/vr_gun_dock.cpp, DRK-004), tested on the shipped file. No game, no SDK.
Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_gun_dock.cpp -o t.exe && ./t.exe
Expect 15 PASS lines and FAILS=0 (2026-11-29).
