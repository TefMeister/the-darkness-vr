// The Darkness VR: leaning and ducking (2026-12-28, DRK-095). See vr_lean.cpp.
#pragma once

#include <cstdint>

struct PPCContext;

namespace dklean {

bool On();                                             // lean.on, in a level, not in the snake's view
// The head sampler, once a sample: the headset's pose as the game keeps it (before the room is turned back) -> the lean of
// that sample, metres right / up / forward in the body's axes; zeros while off.
void Take(const float q[4], const float p[3], float lean[3]);
// The camera hook: the game's camera at `out` (its place at +48) moved by the lean, along the level rows the head has not turned
// yet. client = the game's own kept camera's owner: its kept place is moved along, or the sound would read the lean as a speed.
void MoveCamera(uint8_t* base, uint32_t out, uint32_t client, const float right[3], const float up[3], const float fwd[3], const float lean[3]);
void LastWorldLean(float by[3]);                        // world units, as the newest view has it (zeros while upright or off)
// The hand step's hook, for the player's DRAWN copy, after the pick and before the hands (vr_lean_body.cpp).
void MoveBody(PPCContext& ctx, uint8_t* base, uint32_t ik, uint32_t skel, uint32_t si, uint32_t world, uint32_t cd);
void RegisterVars();

}  // namespace dklean
