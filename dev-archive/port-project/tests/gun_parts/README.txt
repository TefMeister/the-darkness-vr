The places on the right-hand gun the left hand works (src/vr_gun_parts.cpp: front grip, slide, magazine well;
DRK-004 / DRK-015), tested on the shipped file, and checked against the old front-grip dock (src/vr_gun_dock.cpp)
step for step. No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_gun_parts.cpp ../../src/vr_gun_dock.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-11-30).
