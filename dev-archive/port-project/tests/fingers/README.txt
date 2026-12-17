The fingers' bend out of what they would be inside (src/vr_fingers_logic.cpp + src/fingermath.h, DRK-043), tested on
the shipped files. No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_fingers_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-17).
The test checks the rules only (the vote over a list equals Village's own, a finger clears a forearm without a swing
and comes back, two hands share an overlap, the thumb's limit, the gun's and the heads' switches). Where the joints
come from and how the bend is written (vr_fingers.cpp, inside the Hand Poser link's step after the game's hand
placement) is not covered here: that is for the run (fingers.* readouts and dk_fingertrace.csv).
