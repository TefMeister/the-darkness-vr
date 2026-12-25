The ten holster slots (src/vr_slots_logic.cpp, DRK-063 / DRK-064, 2026-12-25), tested on the shipped file. No game, no SDK.
Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_slots_logic.cpp ../../src/vr_carried_logic.cpp ../../src/vr_holster_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0.
