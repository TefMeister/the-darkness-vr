Leaning and ducking (src/vr_lean_logic.cpp, DRK-095): the lean from a head pose, its limits, the body's own turn. No game, no SDK.
Run here:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_lean_logic.cpp ../../src/vr_body_turn_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-28).
