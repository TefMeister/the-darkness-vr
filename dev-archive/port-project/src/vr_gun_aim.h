// vr_gun_aim.h -- The Darkness VR (2026-12-11, DRK-039, the Enhanced VR Presence port, PORTING.md step 7): THE WEAPON
// TAB'S "aim": the gun in the right hand turned, moved and sized from zones.json.
//
// The app's Weapon tab writes, per gun number or for every gun ("default"), seven numbers under "aim":
//   pitch / yaw / roll   degrees: muzzle UP / muzzle LEFT / the gun's top to the LEFT are positive
//   x / y / z            cm: RIGHT / UP / FORWARD (along the barrel)
//   size                 percent: 0 = the game's own size, +30 = 30 % bigger
// vr_zones_link.cpp reads them with the zones (the same file, the same re-read) and hands them over with Set().
//
// HOW IT IS LAID IN (which step runs last): the turn and the move are applied where the RIGHT CONTROLLER's axes and
// place are MADE (vr_hand_ik.cpp ControllerAxes / ControllerPoint, the only two makers), so everything after it sees
// one "controller as aimed": the hand's rotation, the IK target, the dock and the zones, the body touch, the two-hand
// aim, the shot's direction and place, and the gun line-up's learning (which therefore never learns the aim away).
// Nothing is saved into a pose: all zeros puts everything back exactly.
// The size cannot ride the controller: it is the LAST write on the gun's own matrices, in the gun's set-up hook
// (vr_gun_model.cpp, after the place is learned from the unscaled matrix and after the pistol's own parts moved).
//
// The gun's axes are vr_gun_parts.h's (measured 2026-11-30): controller row 0 = the gun's right, row 1 = along the
// barrel toward the PLAYER (back), row 2 = the gun's up.
// [compile-verified 2026-12-11]
#pragma once

namespace dkaim {

inline constexpr int kNumbers = 7;   // pitch yaw roll (degrees), x y z (cm), size (percent)

void RegisterVars();                 // gunaim.*
void Set(const float v[kNumbers]);   // from zones.json (the zones thread)
// The right controller's axes (rows: right, back, up), turned in place. Nothing when all three angles are 0.
void TurnAxes(float ax[3][3]);
// The right controller's place moved by x / y / z along its UNTURNED axes. units_per_m: world units a metre.
void MovePoint(const float ax[3][3], float units_per_m, float pt[3]);
bool Moves();                        // x, y or z is not 0
float Scale();                       // 1 = the game's own size

}  // namespace dkaim
