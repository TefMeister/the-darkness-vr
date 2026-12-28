// The Darkness VR: the zone spheres made in Enhanced VR Presence's Spheres tab, on the port (vr_spheres.cpp),
// 2026-12-28, DRK-039. Build 1: the hand spheres (handzones.json).
#pragma once

#include <string>

#include "vr_fingers_logic.h"

namespace dkspheres {

void RegisterVars();

// Called by the EVP link's file thread every poll: handzones.json in `dir` (with its last backslash) is read again
// when its write time changed; a file that is gone = no spheres; one caught half-written keeps what was read before.
void Poll(const std::wstring& dir);

// Called by vr_fingers.cpp's Measure with both hands' joints read (metres, as drawn this frame), before the step:
// every hand sphere is placed on its arm (in->hand[h].extra / extras), so the OTHER hand's fingers meet it.
// With no file, or spheres.on 0, nothing is added and the fingers are exactly as before.
void AddHandSpheres(dkfingers::In* in, const dkfingers::fm::Sizes& sizes);

// The state file's piece, with its last comma: "handzones":{...},
std::string StateJson();

}  // namespace dkspheres
