// The Darkness VR: the two Darkness heads bend away from Jackie's hands (vr_heads.cpp), 2026-12-02, DRK-022.
#pragma once

namespace dkheads {

void RegisterVars();
// The hand hook (vr_hand_ik.cpp): where the player's hand is drawn now (0 left, 1 right), world units.
void NoteHand(int hand, const float world_pt[3]);

// 2026-12-17 (DRK-043, vr_fingers.cpp): a head as it is drawn now, pushed: its eleven chain joints (bones 1 .. 11) and
// its snout, world units. head 0 = the 48-bone one (hugin), 1 = the 47-bone one (munin). False = not drawn in the last
// 0.3 s (the Darkness is not out).
bool Shape(int head, float joint[12][3]);
// 2026-12-17 (DRK-044 / DRK-045, vr_heads_react.cpp): how much of the touch colour a head shows now (0 .. 1; 0 also
// when it was not drawn lately), and how many hisses are owed to it (each call takes them: the caller starts them).
float Tint(int head);
int TakeHisses(int head);

}  // namespace dkheads
