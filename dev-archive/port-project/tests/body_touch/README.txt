Jackie's hands bumping into his own body, each other and the gun (src/vr_body_touch_logic.cpp, idea 1), tested on the
shipped file. No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp ../../src/vr_body_touch_logic.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (2026-12-02).
The rules and the geometry only. Where the camera, the up axis and the gun's axes really are is for the first run
(touch.* readouts).
