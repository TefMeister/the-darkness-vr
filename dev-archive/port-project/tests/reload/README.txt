The hand reload's rules (src/vr_reload_logic.cpp, DRK-015), tested on the shipped file. No game, no SDK.
Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_reload_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-11-30; 42 checks since 2026-12-03, DRK-025 the eject).
