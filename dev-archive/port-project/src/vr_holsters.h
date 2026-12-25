// The Darkness VR: the right grip at one of the four body spots takes that spot's weapon out (2026-11-30, DRK-015).
// See vr_holsters.cpp.
#pragma once

#include <cstdint>

#include "vr_carried_logic.h"

namespace dkhol {

void RegisterVars();
// 2026-12-11 (DRK-039): each body spot as a point in the room for this head, its bridge key ("rhip" ...) and the reach
int SpotsRoom(const float head_p[3], const float head_q[4], float out[4][3], const char* keys[4], float* reach_m);
// From the pad thread, with every controller read: the raw Quest buttons (SDK patch 11).
void NotePad(uint32_t raw_buttons);

// 2026-12-01 (DRK-021, the weapon wheel), 2026-12-25 (DRK-054): the kinds of gun carried in inventory 0, as the last
// readout saw them (up to `max`); returns how many. -1 = no readout yet.
int CarriedKinds(dkcar::Kind* out, int max);
// Asks the game to equip a gun of this kind on its next tick. False = that kind is in hand already, nothing asked.
bool WantKind(const dkcar::Kind& kind);

}  // namespace dkhol
