A side picture drawn once per eye pair: which frames leave it out (vr_mono_logic.h; 2026-12-27, DRK-073 stage 1).
No game, no SDK. Run from this folder:
  clang++ -std=c++17 -O1 test.cpp -o t.exe && ./t.exe
Expect every line PASS and FAILS=0 (32 checks since b114, which added the game's side: class Builds).
The test checks the pairing rule only. That the drawing layer then skips the right draws, and what the picture looks
like, is for a run (mono.* readouts, a pass ledger of a pair, pictures of both eyes).
