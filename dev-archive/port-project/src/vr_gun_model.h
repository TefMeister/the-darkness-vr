// The Darkness VR: the pistol's slide and magazine seen to move, a magazine seen in the left hand (vr_gun_model.cpp),
// 2026-12-02, DRK-015.
#pragma once

namespace dkgunmodel {

enum Role { kNoRole = 0, kRightGun = 1, kLeftMagazine = 2 };

void RegisterVars();
// The hand hook (vr_one_gun.cpp's DockStep): how far the slide is back (world units) and the magazine's way into the
// well (0 = half way .. 1 = home, < 0 = none there).
void NoteParts(float slide_back, float well_in);
// The held-item hook: is the left-hand record to be drawn now (as a magazine)?
bool LeftDrawn();
// The held-item hook, around the game's own set-up of one record of the drawn player: which record it is.
void Begin(int role);
// True = the record's bones were changed as wanted (or nothing had to change).
bool End();

}  // namespace dkgunmodel
