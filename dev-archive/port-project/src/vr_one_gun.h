// The Darkness VR: one gun in the right hand, and the left hand docks on it with the left grip (vr_one_gun.cpp),
// 2026-11-29, DRK-004.
#pragma once

#include <cstdint>

namespace dkgun {

// Registers the gun.* and dock.* bridge variables; safe to call more than once (the bridge's start calls it).
void RegisterVars();
// gun.one (DK_VR_ONE_GUN, default 1): the player's left-hand gun is not drawn and never fired.
bool OneGunOn();
// The pad read hands over the controllers' raw buttons (SDK patch 11): the left grip is 0x0100.
void NotePad(uint32_t raw_buttons);
// The hand hook hands over the ClientData of every hand-IK object of the player's kind it meets.
void NotePlayerKind(uint32_t client_data);
// The hand hook, once per feed of a player's object with both controllers known (axes as rows X, Y, F in the world):
// while docked, left_pt is moved to the dock spot on the gun. True = docked.
bool DockStep(bool gun_held, const float right_pt[3], const float right_ax[3][3], const float left_ax[3][3], float left_pt[3]);
// The rotation hook: the axes the left hand takes while docked (riding with the gun). False = not docked.
bool DockAxes(float out[3][3]);


// ---- the Grip Zones window's link (vr_zones_link.cpp) ----
// The dock as the window's "grip" zone, in metres and the window's meaning: +x = to the gun's LEFT, y = up (out of the
// right controller's top), z = forward (where it points), r = how near the left controller must be to dock.
struct ZoneNow {
  float x_m, y_m, z_m, r_m;
  float hand_m;      // the left controller's distance from the spot at the last hand solve
  uint32_t gun;      // the model in the right hand's held-item record (0 = no gun out)
  bool docked;
};
void ZoneGet(ZoneNow* out);
void ZoneBuiltIn(ZoneNow* out);                       // the port's own numbers (what RESET in the window gives)
void ZoneSet(float x_m, float y_m, float z_m, float r_m);
// The hand hook hands over its world units per metre (ik.scale) and the right hand's gun (record A's model).
void NoteHand(float units_per_metre, uint32_t right_gun_model);

}  // namespace dkgun

namespace dkzones {
void Start();   // starts the Grip Zones link's file thread; safe to call more than once
}
