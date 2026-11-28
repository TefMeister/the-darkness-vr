// The Darkness VR: the level-view rule's two calls (vr_bridge.cpp), 2026-11-28.
#pragma once

namespace dkctl {

// The camera hook tells the pad code how far the GAME's own camera looks up (+) or down (-), in degrees, before the
// head turns it.
void NoteGamePitch(float degrees);
// True while the drawn view must not take the game's up / down (in a level, ctl.no_pitch and ctl.flat_view on).
bool LevelViewNow();
// Test only (DK_BRIDGE_POKE=1): the camera hook hands over the guest memory's start, and floats the bridge was asked
// to hold (holdf) are written again at every camera build.
void GuestTick(unsigned char* base);
// Aiming by the gun (aim.gun, vr_bridge.cpp). The hand hook hands over where the right controller points in the world
// (a unit vector); the camera hook asks how far the game's own yaw was turned away from the body for it (in turns),
// to turn the drawn view back.
void NoteGunDir(const float fwd[3]);
float AimYawOffsetTurns();
// True while the gun sets the game's angles (and for a moment after); then the drawn view is turned to BodyYawTurns().
bool AimActiveNow();
float BodyYawTurns();
void NoteCamOff(float turns);

}  // namespace dkctl
