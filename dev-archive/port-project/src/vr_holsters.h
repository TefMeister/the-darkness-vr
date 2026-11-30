// The Darkness VR: the right grip at one of the four body spots takes that spot's weapon out (2026-11-30, DRK-015).
// See vr_holsters.cpp.
#pragma once

#include <cstdint>

namespace dkhol {

void RegisterVars();
// From the pad thread, with every controller read: the raw Quest buttons (SDK patch 11).
void NotePad(uint32_t raw_buttons);

}  // namespace dkhol
