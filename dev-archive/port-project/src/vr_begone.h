// The Darkness VR: the BeG0nE recorders (camera jitter, ghost hand), 2026-11-28. See vr_begone.cpp.
#pragma once

namespace dkbg {

// The headset pose was just read (OpenXR local space): orientation x y z w, position in metres.
void Head(const float q[4], const float p[3]);
// One controller was just read with it: hand 0 left, 1 right; grip = px py pz qx qy qz qw.
void Hand(int hand, bool tracked, const float grip[7]);
// The game's camera was just written for a first eye: the view rows (right, screen-down, forward) and the position.
void Camera(const float right[3], const float down[3], const float fwd[3], const float pos[3]);
// A pair of eye pictures just went out.
void Present();
// Ghost hand: where the controller says the player's hand should be (world units), and where the game's hand solver
// was asked to put it (the position row of the solver's hand matrix).
void HandReal(int hand, bool tracked, const float p[3]);
void HandGame(int hand, const float p[3]);

}  // namespace dkbg
