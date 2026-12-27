// The Darkness VR: the left hand is lent the held gun's model so its magazine shows there (vr_left_mag.cpp, 2026-12-27,
// DRK-069). The rules: vr_left_mag_logic.h.
#pragma once

#include <cstdint>

namespace dklend {

void RegisterVars();
// The held-item hook (vr_one_gun.cpp), when a character drawer asks about record A (at_a) or record B of the drawn
// player's ClientData `cd`, BEFORE the hook reads the record itself. `base` = the guest memory.
// one_gun = the one-gun rule is on (with it off a lent record would be drawn as a whole second gun: never lent then).
void AtAsk(uint8_t* base, uint32_t cd, bool at_a, bool one_gun);

}  // namespace dklend
