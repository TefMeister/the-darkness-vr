// The Darkness VR: the right grip at one of the body spots takes that spot's weapon out (2026-11-30, DRK-015); since
// 2026-12-25 five spots with a short and a long press each, and any gun in any of them (DRK-063, DRK-064).
// See vr_holsters.cpp.
#pragma once

#include <cstdint>

#include "vr_carried_logic.h"
#include "vr_holster_logic.h"

namespace dkhol {

void RegisterVars();
// 2026-12-11 (DRK-039): each body spot as a point in the room for this head, its bridge key ("rhip" ...) and the reach
int SpotsRoom(const float head_p[3], const float head_q[4], float out[kSpots][3], const char* keys[kSpots], float* reach_m);
// From the pad thread, with every controller read: the raw Quest buttons (SDK patch 11) and the right trigger 0..1.
void NotePad(uint32_t raw_buttons, float right_trigger);

// 2026-12-01 (DRK-021, the weapon wheel), 2026-12-25 (DRK-054): the kinds of gun carried in inventory 0, as the last
// readout saw them (up to `max`); returns how many. -1 = no readout yet.
int CarriedKinds(dkcar::Kind* out, int max);
// Asks the game to equip a gun of this kind on its next tick. False = that kind is in hand already, nothing asked.
bool WantKind(const dkcar::Kind& kind);
// 2026-12-25 (DRK-064): the same for a gun picked on the wheel, which then also waits for a holster: the next right grip
// at a spot puts it there (until a shot is fired, or holster.place_ms).
bool PickedOnWheel(const dkcar::Kind& kind);
// 2026-12-26 (DRK-066): is this RPG object (character + 656) one of the player's? Known from the first tick of the
// player's button handling on; other characters pair their guns too, and those stay the game's.
bool PlayerRpg(uint32_t rpg);

}  // namespace dkhol
