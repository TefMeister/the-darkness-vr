// The Darkness VR: the SHOT follows the controller, the view does not (vr_shot_aim.cpp), 2026-11-28.
#pragma once

namespace dkshot {

// The hand hook hands over where a controller of the player's is and points in the world (hand 0 left, 1 right;
// fwd a unit vector, pos in world units), every time the game solves that hand.
void NoteHand(int hand, const float fwd[3], const float pos[3]);

}  // namespace dkshot
