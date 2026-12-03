Two-handed long guns (src/vr_two_hand_logic.cpp, DRK-024), tested on the shipped file. No game, no SDK. Run here:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_two_hand_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-03). Covers the rules only; the hooks are for the first run.
