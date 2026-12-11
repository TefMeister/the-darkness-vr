// The Darkness VR: the right grip at one of the four body spots takes that spot's weapon out (2026-11-30, DRK-015).
// See vr_holsters.cpp.
#pragma once

#include <cstdint>

namespace dkhol {

void RegisterVars();
// 2026-12-11 (DRK-039): each body spot as a point in the room for this head, its bridge key ("rhip" ...) and the reach
int SpotsRoom(const float head_p[3], const float head_q[4], float out[4][3], const char* keys[4], float* reach_m);
// From the pad thread, with every controller read: the raw Quest buttons (SDK patch 11).
void NotePad(uint32_t raw_buttons);

// 2026-12-01 (DRK-021, the weapon wheel): the distinct item numbers (+ 320) carried in inventory 0, as the last
// readout saw them (up to `max`); returns how many. -1 = no readout yet.
int CarriedNumbers(int32_t* out, int max);
// The item number in the right hand now (0 = the empty hands).
int32_t HeldNumber();
// Asks the game to equip this item number on its next tick, as a holster spot would (never the held one: that would
// put it away).
void WantItem(int32_t number);

}  // namespace dkhol
