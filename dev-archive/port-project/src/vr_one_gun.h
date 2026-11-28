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

}  // namespace dkgun
