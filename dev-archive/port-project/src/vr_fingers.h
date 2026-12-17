// The Darkness VR: every finger bone its own shape; a finger that would be inside the other arm, the gun or a Darkness
// head bends out of the way (vr_fingers.cpp), 2026-12-17, DRK-043.
#pragma once

#include <cstdint>

namespace dkfingers {

void RegisterVars();

// Both are called by the ONE part that owns the finger joints, the Hand Poser link's step after the game's hand
// placement (vr_hand_poser_link.cpp, AfterIk), on the player's skeleton instance:
// Apply, after it has written the joints it holds and BEFORE it re-composes: last frame's bends are turned into the
//   finger joints' local matrices (on top of whatever is there: the game's own fingers or a pose). recompose[t][tf]
//   is set for every finger whose joints were changed, t / tf in the LINK's order (t 0 = bones 16, 38-52 = the right
//   hand, 1 = bones 21, 53-67 = the left; tf 0 = the thumb, then index .. little).
// Measure, after it has re-composed: the joints as they are drawn now are measured against everything, and the bends
//   for the NEXT frame worked out (one frame late, as in Village: the hand's place is only final here).
void Apply(uint8_t* base, uint32_t locals, bool recompose[2][5]);
void Measure(uint8_t* base, uint32_t skel, uint32_t worlds);

}  // namespace dkfingers
