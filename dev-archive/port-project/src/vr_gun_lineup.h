// The Darkness VR: every gun its own right-hand pose, so its barrel lies along the controller's line
// (vr_gun_lineup.cpp, 2026-12-07 late, DRK-027, port b080). The maths: dkgt::LineUp (vr_gun_table.h).
#pragma once

namespace dklineup {

// Registers guns.lineup, guns.lineup_redo, guns.lineup_text and loads dk_gun_lineup.txt; safe to call more than once.
void Start();

// The hand poser (vr_hand_pose.cpp HandRows), for the RIGHT hand while its slot has no pose of its own: o_used = the
// pose the hand is placed with now (slot 0's, the empty hands). True = o_out holds the held gun's own pose (taken once,
// from where the game drew it under o_used, then kept in the file); false = keep o_used.
bool RightPose(const float o_used[3][3], float o_out[3][3]);

}  // namespace dklineup
