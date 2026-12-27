The left hand lent the held gun's model so its magazine shows there (vr_left_mag_logic.h), and where that magazine
sits in the hand (vr_gun_model_logic.h, LeftOff); 2026-12-27, DRK-069. No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_gun_model_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0.
The test checks the rules only: when record B is written, with what, and when it is given back. That the drawer then
draws it, and that the magazine lands in the palm, is for the first run (leftmag.* and gunmodel.left* readouts, a picture).
