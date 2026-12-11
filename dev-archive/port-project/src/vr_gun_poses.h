// vr_gun_poses.h -- The Darkness VR (2026-12-11, DRK-039, the Enhanced VR Presence port, PORTING.md step 8): THE HAND
// POSES TAB: a hand on the gun takes the finger pose FILE made for that gun and spot.
//
// The app's Hand poses tab writes one small file per gun and spot into <game>\reframework\data\hand_poser\guns\:
//   "<gun>.json"                 the RIGHT hand holding that gun
//   "<gun> @ <spot>.json"        a hand at a spot on that gun (the left hand docked on a zone: the spot is the zone's
//                                own word on that gun: "front grip", "slide", "pump", "magazine well" ...)
//   "any gun @ <spot>.json"      the same spot on every gun
// each {"joints": {"L_IndexF1": [x, y, z], ...}} in degrees (the local angles vr_hand_poser_link.cpp writes and reads:
// about the model's bind axes, x first; NOT Village's joint-frame angles, so a file made for one game is not the
// other's: each game has its own folder).
//
// This part only PICKS the files (five times a second: the gun's plain name from the gun table, the left hand's spot
// from the dock), re-reads one when it changed, and hands the joints to vr_hand_poser_link.cpp (SetFilePoses), which
// already writes finger joints after the hand solve and re-composes them. It also gives vr_evp_link.cpp the state
// keys the tab reads: the gun's name, each hand's spot, the file each hand took, and every finger's angles as drawn.
// A newly taken or changed pose is eased in over 0.12 s by the writer (vr_hand_poser_link.cpp, port b086; Village's time).
// The right hand's one spot is "trigger pulled" (the right trigger past half), as on Village (port b086).
// Switch: poser.files (DK_POSES=0). [compile-verified 2026-12-11]
#pragma once

#include <string>

namespace dkgposes {

void Start();                 // the picking thread; safe to call more than once
std::string StateJson();      // "gunname":...,"lspot":...,"rspot":...,"lpose":...,"rpose":...,"lj":[...],"rj":[...],

}  // namespace dkgposes
