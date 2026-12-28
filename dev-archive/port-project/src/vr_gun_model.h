// The Darkness VR: a gun's slide, handle or pump and its magazine seen to move, a magazine seen in the left hand
// (vr_gun_model.cpp), 2026-12-02, DRK-015; every gun of vr_gun_table.cpp with such a part since 2026-12-23 (b093).
#pragma once

#include "vr_gun_model_logic.h"
#include "vr_gun_table.h"

namespace dkgunmodel {

enum Role { kNoRole = 0, kRightGun = 1, kLeftMagazine = 2 };

void RegisterVars();
// The hand hook (vr_one_gun.cpp's DockStep): how far the slide is back (world units) and the magazine's way into the
// well (0 = half way .. 1 = home, < 0 = none there).
void NoteParts(float slide_back, float well_in);
// 2026-12-22 (DRK-039 Moves): while Enhanced VR Presence plays the magazine's pull: the magazine drawn moved by
// off_model (the model's own space, world units). on = false: the reload's own look again.
void NoteMagMove(bool on, const float off_model[3]);
// the magazine's way out of the gun in the model's own space, not made a unit, and how far until it is clear of it (world
// units): gun = its index in vr_gun_table.cpp (its own row there); -1, or a gun with no magazine = the 1911's
void MagWay(int gun, float down[3], float* length);
// The held-item hook: is the left-hand record to be drawn now (as a magazine)?
bool LeftDrawn();
// The held-item hook, around the game's own set-up of one record of the drawn player: which record it is.
void Begin(int role);
// True = the record's bones were changed as wanted (or nothing had to change).
bool End();
// 2026-12-07 (DRK-027): the gun the drawn right hand holds, as vr_gun_table.h knows it (-1 = none of them, or not drawn
// in the last kGunFreshMs), and where its model sits in the right hand (rel; Sane() says whether it can be used).
int HeldGun(dkgt::Rel* rel);
// 2026-12-28 (DRK-039, the app's gun shapes): that gun, and where its parts were at its last draw, in its own space:
// part[0] its frame (the gun's own origin as the frame carries it), [1] what is pulled back (slide, bolt, handle, pump), [2] its magazine; `there` false = it has none,
// or the magazine is out of the gun. One picture old, as the fingers are.
constexpr int kPartPoses = 3;
int HeldParts(dkgt::Rel* rel, dkgm::PartPose part[kPartPoses]);

}  // namespace dkgunmodel
