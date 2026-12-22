The fingers per key of a part's move (src/vr_pose_keys_logic.cpp; DRK-039, 2026-12-22): which two pose files a frame
takes, the blend between them as a turn (in the finger writer's own angle order, checked against a matrix built
separately here), and the ease's rule under a target that moves at every hand solve.
No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_pose_keys_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0.
