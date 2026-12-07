Jackie's body follows the headset (src/vr_body_turn_logic.cpp, DRK-028). A pretend game turns at the stick's push and walks
at the left stick's push; no game, no SDK. Run here:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_body_turn_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-07).
