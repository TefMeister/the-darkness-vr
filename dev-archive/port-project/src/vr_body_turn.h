// The Darkness VR: Jackie's body follows the headset, turn and step (vr_body_turn.cpp, 2026-12-07, DRK-028).
// The rules: vr_body_turn_logic.h.
#pragma once

namespace dkbody {

// The camera hook, every camera build BEFORE the head turns the rows: the game's own camera (flat forward / right
// rows and its position, world axes). Runs the logic once a game frame.
void Frame(const float fwd[3], const float right[3], const float pos[3]);

// The head sampler (vr_xr_head.cpp), before anything else sees a new head: the raw head, for the step's neck; then the
// room turned back by what the body turned: the head's orientation, and the controllers about the head.
void NoteRawHead(const float q[4], const float p[3]);
void TurnQuat(float q[4]);
void TurnPose(float pose[7], const float head_p[3]);   // px py pz qx qy qz qw

// The pad read (vr_bridge.cpp): the player's sticks in, the pushes out (0 when none). True = in a level and on.
bool Pad(float user_rx, float user_lx, float user_ly, float* rx, float* lx, float* ly);

float TurnedDeg();      // how far the room is turned back now, degrees right
void TurnPoseBy(float deg, float pose[7], const float head_p[3]);   // a pose (x y z, x y z w) about the head by that much

void RegisterVars();

}  // namespace dkbody
