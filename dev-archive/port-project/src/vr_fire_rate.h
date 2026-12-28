// The Darkness VR: how fast the automatic guns fire (2026-12-28, DRK-081). See vr_fire_rate.cpp.
#pragma once

#include <cstdint>

namespace dkrate {

// The shot's count (sub_82325CA8), after the game's own, for the item in the player's right hand and a real shot only.
void AfterShot(uint8_t* base, uint32_t item);
void RegisterVars();

}  // namespace dkrate
