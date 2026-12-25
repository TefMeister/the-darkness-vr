Which guns are carried, told apart (src/vr_carried_logic.cpp, DRK-054), tested on the shipped file. No game, no SDK.
Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_carried_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-25).
