// The Darkness VR: the link to the Hand Poser window (DRAFT 2026-11-15, plan step 2). See vr_hand_poser_link.cpp.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>

#include "vr_pose_keys_logic.h"

struct PPCContext;

namespace dkposer {

// Registers the poser.* bridge variables and starts the file thread (state.json out, command.json in); safe to call
// more than once. Does nothing further while poser.on = 0 (DK_POSER=1 switches it on at launch).
void Start();

// Call from the sub_821BF988 hook AFTER the original has run (so after the explicit-target IK solve), with the
// skeleton (r4) and skeleton instance (r5) saved at the hook's ENTRY, and only for the player's skeleton instance.
// Writes every held finger / hand joint's local turn into *(SI+32) and re-composes those bones (and everything below
// them) with the game's own composer sub_82420678. ctx's volatile registers (r3, the return value, included) are put
// back before it returns. No-op when nothing is held and nothing is asked for.
void AfterIk(PPCContext& ctx, uint8_t* base, uint32_t skel, uint32_t si);
// 2026-12-28 (DRK-039): the Body tab's limbs (vr_body.cpp), then the fingers measured as drawn. Always after AfterIk
// and after the LAST arm solve of the hand step: straight after AfterIk when sub_821BF988 placed a hand, else after the
// game's own hand IK sub_821B8300, which the game runs next and which must not start from scaled bones (vr_hand_ik.cpp).
void BodyStep(PPCContext& ctx, uint8_t* base, uint32_t skel, uint32_t si);
// The game's composer sub_82420678 called on one bone and everything below it, under parent_world (the guest address of
// a composed matrix). ctx's volatile registers are put back; it may stand before a hooked original as well as after.
void Recompose(PPCContext& ctx, uint8_t* base, uint32_t skel, int start, uint32_t parent_world, uint32_t si);

// The held-gun number (vr_hand_pose.cpp's pose.held): reported to the window as "gun <n>" ("" for 0 = empty hands),
// so Hand Poser keeps one pose per gun by itself.
void NoteGun(uint32_t value);

// 2026-12-11 (DRK-039, Enhanced VR Presence's Hand poses tab; vr_gun_poses.cpp picks the files):
// ParsePose: one pose file's text ({"joints": {"L_IndexF1": [x, y, z], ...}}, degrees, the angles this file's
//   EulerToRows takes) -> that hand's finger bones in radians, added to *out. False = not readable now (half-written).
// SetFilePoses: the joints the files hold from now on (both hands; empty = none). The Hand Poser window's own holds
//   (command.json) win over them. Applied while poser.files = 1 (the default; DK_POSES=0 switches it off).
// Fingers: a hand's 15 finger joints as last drawn, local degrees x y z each, in the APP's order (Index 1-3, Middle,
//   Ring, Pinky, Thumb); app_hand 0 = left, 1 = right. False = not seen in the last two seconds.
inline constexpr int kFingerNumbers = 45;
bool ParsePose(const std::string& text, bool left, std::map<int, std::array<float, 3>>* out);
// 2026-12-22 (the fingers per key of a move, vr_pose_keys_logic.h): left_keys = the left hand's posed keys of the move
//   its zone has (move -1 = none). While that move is live the left fingers are blended from them at every hand solve.
void SetFilePoses(const std::map<int, std::array<float, 3>>& held, const dkpk::Set& left_keys);
bool Fingers(int app_hand, float out[kFingerNumbers]);

}  // namespace dkposer
