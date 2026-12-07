Every gun's grip zones on its own model (src/vr_gun_table.cpp, DRK-027), tested on the shipped file. No game, no SDK. Run here:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_gun_table.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-07). Covers the table and the hand-place maths only; which gun the game
draws and where is for the first run (gunmodel.gun, gunmodel.rel).
