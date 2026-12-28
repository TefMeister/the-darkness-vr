// The Darkness VR: Enhanced VR Presence's Body tab on the port (vr_body.cpp), 2026-12-28, DRK-039.
// Build 1: a limb's width, a hand's size. Build 2: the arm's lengths and the shoulder. The rules are vr_body_logic.cpp.
#pragma once

#include <cstdint>
#include <string>

struct PPCContext;

namespace dklimbs {

void RegisterVars();

// Called by the EVP link's file thread every poll: body.json in `dir` (with its last backslash) is read again when
// its write time changed; a file that is gone = the game's own body.
void Poll(const std::wstring& dir);

constexpr int kChains = 4;           // the right arm, the left arm, the right leg, the left leg
struct Redo { int root[kChains]; int parent[kChains]; int n; };   // bones to re-compose from, each under its parent's world

// ---- round the game's arm solve (2026-12-28, build 2: the hook on sub_821EE4E0 in vr_hand_ik.cpp) ----------------
// What BeforeSolve lent the solve and AfterSolve takes back: guest addresses and the words that stood there.
struct Lent { uint32_t collar_at = 0u, target_at = 0u, collar[3] = {}, target[3] = {}; };   // an address of 0 = nothing lent
// Before the original: the solve is shown the arm as long as body.json asks, and a bigger hand's grip point is put back
// on the target. solver_chain is the solve's own chain byte; target its 64-byte matrix with the turn already final;
// character the solve's r8 (read only, for limbs.pull). ONLY for a skeleton instance whose hand step ends in the Hand
// Poser link's BodyStep: the two halves go together. Nothing is written when the file asks for nothing.
void BeforeSolve(PPCContext& ctx, uint8_t* base, uint32_t skel, uint32_t si, uint32_t target, uint32_t solver_chain,
                 uint32_t character, Lent* lent);
void AfterSolve(uint8_t* base, const Lent& lent);

// ---- the Body step ----------------------------------------------------------------------------------------------
// Called by the Hand Poser link's BodyStep on the player's skeleton instance, after the game's hand placement and
// after every other writer of a hand joint, BEFORE the fingers are measured: the limb bones' locals are scaled
// (or put back when the file asks for nothing any more). redo names what the caller has to re-compose.
void Apply(uint8_t* base, uint32_t si, uint32_t nodes, uint32_t locals, Redo* redo);
// After the caller's re-compose: the arms as drawn are read back (limbs.left_hand, limbs.grip_off_left, ...).
void ReadBack(uint8_t* base, uint32_t si, uint32_t nodes, uint32_t worlds);

}  // namespace dklimbs
