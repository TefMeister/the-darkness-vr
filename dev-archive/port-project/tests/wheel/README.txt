The weapon and power wheels (src/vr_wheel_logic.cpp, src/vr_wheel_draw.cpp; DRK-021, 2026-12-01). No game, no SDK.
Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_wheel_logic.cpp -o t.exe && ./t.exe
  clang++ -std=c++17 -O2 draw_test.cpp ../../src/vr_wheel_draw.cpp -lgdi32 -o d.exe && ./d.exe <a folder>
Expect every line PASS and FAILS=0 (2026-12-01: 27 of 27, and 3 of 3). draw_test also writes wheel_right.bmp,
wheel_powers.bmp and wheel_eight.bmp (on a checker, so the see-through parts show) to look at.
