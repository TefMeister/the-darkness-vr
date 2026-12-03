// The Darkness VR: a test switch that gives Jackie items by template name (2026-12-03, DRK-024). See vr_give.cpp.
#pragma once

#include <cstdint>

struct PPCContext;

namespace dkgive {

void RegisterVars();
// On the game thread, once a tick, right after the player character's own button handling (vr_holsters.cpp's hook
// on sub_8211C540): `chr` = the player's character object.
void GameTick(PPCContext& ctx, uint8_t* base, uint32_t chr);

}  // namespace dkgive
