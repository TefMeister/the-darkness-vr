A gun's moving part played frame by frame with the hand keyed along it (src/vr_part_move_logic.cpp; DRK-039 "Moves",
2026-12-22): reading the app's tracks.json, the hand's place and turn at a frame, and both laid into the port's rows.
No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_part_move_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0.
