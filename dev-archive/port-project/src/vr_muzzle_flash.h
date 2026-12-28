// The Darkness VR: the player's own muzzle flash, smaller (DRK-080), 2026-12-28. See vr_muzzle_flash.cpp.
#pragma once

#include <cstdint>

namespace dkflash {

void RegisterVars();   // flash.*

// The held-item flash hook (sub_821D4E18), for a record of the player's: which effects are theirs, by instance pointer.
void NoteRecord(uint8_t* base, uint32_t record);
// The game second the newest flash of that record began at; false = no effect was ever started on it.
bool Start(uint8_t* base, uint32_t record, double* start);

}  // namespace dkflash
