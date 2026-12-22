// The Darkness VR: the fingers per key of a part's move (2026-12-22, DRK-039). Pure logic, no SDK; vr_gun_poses.cpp
// collects the key files, vr_hand_poser_link.cpp blends them at the frame on every hand solve; tests/pose_keys/ covers it.
//
// Enhanced VR Presence's Hand poses tab writes, for a move's key at frame N, the file "<gun> @ <spot> @ N.json"; the key
// at frame 0 is the spot's own file "<gun> @ <spot>.json". Inside a move the left hand's fingers are the two files either
// side of the frame, blended (Visceral RE8's rule, handpose.cpp 2026-12-14, RE8-140):
//   - lo = the last POSED key at or below the frame, hi = the first posed key at or above it;
//   - a key with no pose file is not in the list (it keys the hand's place only);
//   - nothing below the frame: hi alone; nothing above: lo alone;
//   - a joint in only one of the two files is taken from that file.
// Each joint is blended as a TURN (the short way round), never angle by angle. The angles are the finger writer's own:
// R = Rz(z) Ry(y) Rx(x) (vr_hand_poser_link.cpp EulerToRows). That is NOT dkmove::EulerDeg's order (the hand's turn).
//
// The ease (EaseStep) is the writer's 0.12 s blend from one pose to another, with the one rule a moving target needs:
// while the same move is live from one solve to the next, a changed target only moves the END of the ease. Restarting it
// at every change would hold the fingers still for as long as the part moves (the frame moving IS the blend there).
#pragma once

#include <array>
#include <map>
#include <vector>

namespace dkpk {

using Joints = std::map<int, std::array<float, 3>>;   // bone -> x y z in radians

struct KeyPose {
  int at = 0;        // the key's frame; 0 = the spot's own file
  Joints joints;     // never empty in a list handed to Blend
};

struct Set {         // the left hand's posed keys of the move its zone has
  int move = -1;     // dkgun::Move, -1 = none
  int zone = -1;     // dkparts::Zone the move's hand is on
  std::vector<KeyPose> keys;   // by frame, rising
};

// x y z (radians, R = Rz Ry Rx) <-> a unit quaternion x y z w
void QuatOf(const std::array<float, 3>& e, float q[4]);
std::array<float, 3> EulerOf(const float q[4]);

// The fingers at a frame. False = the list is empty (*out untouched). *lo_at / *hi_at = the two keys used (the same
// number when only one is), *k = the share of hi (0..1).
bool Blend(const std::vector<KeyPose>& keys, float frame, Joints* out, int* lo_at, int* hi_at, float* k);

struct Ease {
  std::array<float, 3> from{}, to{}, shown{};
  float at_s = 0.0f;   // when it started
};
// One solve of a joint already eased before: takes the target, sets e->shown. same_move = this joint is inside the same
// move as at the last solve (then a changed target does not restart the ease).
void EaseStep(Ease* e, const std::array<float, 3>& target, float now_s, float ease_s, bool same_move);

}  // namespace dkpk
