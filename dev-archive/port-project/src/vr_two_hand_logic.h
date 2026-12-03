// The Darkness VR: a long gun held in both hands (2026-12-03, /pd, static; DRK-024). Pure logic, no SDK; vr_hand_ik.cpp
// and vr_one_gun.cpp feed it; tests/two_hand/ covers it.
//
// Tefa 2026-12-03: "see if you can get two handing long weapons working in the darkness". The one-gun rules stay
// (2026-11-29: one gun in the right hand, the left hand docks with LG). What is new for a LONG gun:
//   1. THE AIM. While the left hand is docked on the front grip, the gun points from the right hand to the LEFT
//      CONTROLLER: the right controller's axes are turned by the smallest turn that lays the barrel on that line, so
//      the roll (the gun's cant) still comes from the right hand. The shot follows by itself: since port b041 it
//      leaves along the gun model's own barrel (shot.aim 2).
//   2. WHERE THE LEFT HAND SITS. A long gun's fore-end is long: the front-grip spot follows the left controller along
//      the barrel between back_min and back_max (in the gun's "back" coordinate, so both are negative = ahead of the
//      right hand), at the pistol grip spot's height and side. The hand catches anywhere along it within `reach`.
//   3. A pistol is not changed (its hands are a few cm apart: a line between them would shake).
// Axes are rows in the game world, as in vr_gun_parts.h: [0] = the gun's right, [1] = along the barrel, + = BACK,
// [2] = the gun's up. World units (about inches, 39.37 a metre).
#pragma once

#include <cstdint>

namespace dktwo {

constexpr int kRight = 0, kBack = 1, kUp = 2;

// The weapon classes of the game whose guns are held as long guns (dossier 6j, the class table): their vtables.
constexpr uint32_t kVtShotGun = 0x8206DFF0u;
constexpr uint32_t kVtShotGunPit = 0x8206E110u;
constexpr uint32_t kVtRifle = 0x8206C490u;
constexpr uint32_t kVtMiniGun = 0x8206BF68u;
constexpr uint32_t kVtGun = 0x8206F578u;      // CRPG_Object_Gun: the pistols, and perhaps the SMGs / assault rifles

struct Settings {
  float min_sep = 6.0f;      // the hands nearer than this (about 15 cm): no two-hand aim, the line would shake
  float back_min = -26.0f;   // the furthest forward the left hand sits on a long gun (about 66 cm ahead of the right)
  float back_max = -5.0f;    // the nearest (about 13 cm ahead)
  float reach = 6.0f;        // how near the barrel line the left controller must be to catch (about 15 cm)
};

// A long gun? The held item's vtable; `gun_too` = treat CRPG_Object_Gun (pistols, maybe SMGs) as long as well (test).
bool LongKind(uint32_t vtable, bool gun_too);

// The two-hand aim. ax = the right controller's axes (rows); out = the same axes turned so that the front grip,
// grip_spot[kRight] to the side and grip_spot[kUp] up (the fore-end sits BELOW the barrel line through the right
// grip), lands on left_pt: the barrel then runs parallel to the hands' line, above it, as on a real long gun.
// 2026-12-03 (the first run, n=1 per placement): b070 turned the barrel itself onto left_pt, which pointed the gun
// about 8 degrees low with the left hand 30 cm ahead (the grip spot is 1.76 units below the barrel line).
// False (out untouched) when the hands are nearer than min_sep.
bool Aim(const float right_pt[3], const float ax[3][3], const float left_pt[3], const float grip_spot[3],
         const Settings& s, float out[3][3]);

// Where the front-grip spot is on a long gun for this left controller, in the gun's {right, back, up}: the pistol's
// side and height (grip_spot[0], [2]) and the left controller's place along the barrel, held between back_min and
// back_max.
void LongGripSpot(const float right_pt[3], const float ax[3][3], const float left_pt[3], const float grip_spot[3],
                  const Settings& s, float out_spot[3]);

}  // namespace dktwo
