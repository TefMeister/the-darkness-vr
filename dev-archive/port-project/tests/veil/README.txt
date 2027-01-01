The dark frame shown while the Darkness speaks (src/vr_veil_logic.h; DRK-105, 2027-01-01). No game, no SDK.
Run from this folder:
  clang++ -std=c++17 -O2 test.cpp -o t.exe && ./t.exe <a folder>
Expect every line PASS and FAILS=0 (2027-01-01: 28 of 28). It also writes veil_full.bmp, veil_half.bmp and veil_start.bmp (over a
bright checker, so the see-through parts show) to look at.
