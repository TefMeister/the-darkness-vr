// The Darkness VR: Enhanced VR Presence's Body tab on the port (vr_body.cpp), 2026-12-28, DRK-039.
// Build 1: a limb's width, a hand's size. The rules are vr_body_logic.cpp.
#pragma once

#include <cstdint>
#include <string>

namespace dklimbs {

void RegisterVars();

// Called by the EVP link's file thread every poll: body.json in `dir` (with its last backslash) is read again when
// its write time changed; a file that is gone = the game's own body.
void Poll(const std::wstring& dir);

constexpr int kChains = 4;           // the right arm, the left arm, the right leg, the left leg
struct Redo { int root[kChains]; int parent[kChains]; int n; };   // bones to re-compose from, each under its parent's world

// Called by the Hand Poser link's AfterIk on the player's skeleton instance, after the game's hand placement and
// after every other writer of a hand joint, BEFORE the fingers are measured: the limb bones' locals are scaled
// (or put back when the file asks for nothing any more). redo names what the caller has to re-compose.
void Apply(uint8_t* base, uint32_t nodes, uint32_t locals, Redo* redo);
// After the caller's re-compose: the hand bones' size as drawn is read back (limbs.left_hand / limbs.right_hand).
void ReadBack(uint8_t* base, uint32_t worlds);

}  // namespace dklimbs
