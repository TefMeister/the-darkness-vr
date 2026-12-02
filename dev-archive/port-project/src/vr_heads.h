// The Darkness VR: the two Darkness heads bend away from Jackie's hands (vr_heads.cpp), 2026-12-02, DRK-022.
#pragma once

namespace dkheads {

void RegisterVars();
// The hand hook (vr_hand_ik.cpp): where the player's hand is drawn now (0 left, 1 right), world units.
void NoteHand(int hand, const float world_pt[3]);

}  // namespace dkheads
