// The Darkness VR: Jackie does not play with his pistols while he stands still (2026-12-28, F-752). See vr_gunplay.cpp.
#pragma once

#include <cstdint>

namespace dkidle {
void GameTick(uint8_t* base, uint32_t character);   // the player's, once a game tick, on the game's own thread
}
