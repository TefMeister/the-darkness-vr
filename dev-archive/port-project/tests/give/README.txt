The give-items test switch's rules (src/vr_give_logic.cpp, DRK-024), tested on the shipped file.
No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_give_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-03: 31 checks, b075).
The test checks which names a request means and the pace only. That the game's pickup (sub_8218B4C0) takes the
name and puts the item into the inventory is not covered here: that is for the first run (give.* and holster.inv).
