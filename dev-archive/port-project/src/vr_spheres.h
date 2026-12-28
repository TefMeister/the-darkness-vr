// The Darkness VR: the zone spheres made in Enhanced VR Presence's Spheres tab, on the port (vr_spheres.cpp),
// 2026-12-28, DRK-039. Build 1: the hand spheres (handzones.json); build 2: the gun's own shapes (gunshapes.json).
#pragma once

#include <string>

#include "vr_fingers_logic.h"

namespace dkspheres {

void RegisterVars();

// Called by the EVP link's file thread every poll: handzones.json and gunshapes.json in `dir` (with its last backslash) is read again
// when its write time changed; a file that is gone = no spheres; one caught half-written keeps what was read before.
void Poll(const std::wstring& dir);

// Called by vr_fingers.cpp's Measure with both hands' joints read (metres, as drawn this frame), before the step:
// every hand sphere is placed on its arm (in->hand[h].extra / extras), so the OTHER hand's fingers meet it.
// With no file, or spheres.on 0, nothing is added and the fingers are exactly as before.
void AddHandSpheres(dkfingers::In* in, const dkfingers::fm::Sizes& sizes);

// The same place, after the hand's things (the gun's one tube, the heads) are listed: the shapes made for the gun in the
// right hand are placed on it, on its slide / bolt / pump or its magazine, and take the place of that one tube: both
// hands' fingers meet them (a hand docked on the gun meets nothing, as before; spheres.gun_right 0 = the free hand only).
// With no shapes for this gun nothing is changed.
void AddGunShapes(dkfingers::In* in, const dkfingers::fm::Sizes& sizes);

// The state file's pieces, each with its last comma: "handzones":{...},"gunshapes":{...},
std::string StateJson();
// a picked sphere's world place and frame in the ROOM; not ok when there is no view or no hands (vr_solids.cpp too)
struct Sel;
Sel InRoom(const Sel& world);

}  // namespace dkspheres
