// The Darkness VR: the sounds of working a gun by hand (2026-12-28, DRK-079). See vr_gun_sounds.cpp.
#pragma once

#include <cstdint>

struct PPCContext;

namespace dksound {

enum Step { kOut = 0, kIn, kBack, kHome, kDry, kSteps };   // magazine (cylinder) out, magazine or round in, slide / bolt / pump back and home, a dry trigger

void Want(Step step);                                      // any thread: heard on the game's next tick, at the gun
// The hand thread, every feed: how far the slide, bolt or pump is back (0 to 1 of its stroke) and where the gun hand is.
void Slide(bool gun_held, float part, const float hand[3]);
void Trigger(bool pulled, bool held_back);                 // the pad thread: the right trigger before it is held back
void GameTick(PPCContext& ctx, uint8_t* base, uint32_t character);
void RegisterVars();

}  // namespace dksound
