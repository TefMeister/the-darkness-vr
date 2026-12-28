// The Darkness VR: Enhanced VR Presence's Timings tab on the port (vr_shot_clock.cpp), 2026-12-28, DRK-039: a shot's clock,
// the recoil kick from kick.json, FIRE held on a frame. The rules are vr_shot_clock_logic.cpp.
#pragma once

#include <cstdint>
#include <string>

struct PPCContext;

namespace dkkick {

void RegisterVars();                 // kick.*
// The EVP link's file thread, every poll: kick.json in `dir`, and what evp.json says of FIRE (the app gone: fire = false).
void Poll(const std::wstring& dir);
void SayFire(bool fire, double seq, float frame, float slow);
std::string StateJson();             // "\"fire\":{...}," for evp_state.json

void Shot();                         // the fire hook: a shot of the player's leaves the gun now

// The hand hook, for the player's own body only, before anything uses the right hand: the kick of this hand sample (once a
// sample, so both eyes and every solve of it show the same one). gun = the right hand's gun model (0 = none).
void Sample(uint32_t serial, uint32_t gun);
// The right controller's place and axes (rows right, back, up) as aimed -> kicked. Everything after it rides the gun.
void LayOn(float units_per_m, float pt[3], float ax[3][3]);
void TurnOn(float ax[3][3]);         // the rotation hook: the axes alone
// The gun model's hook: what to ADD to the slide / bolt / handle of table gun `gun`, world units; game_back = how far the
// game's own animation has it. On an ordinary shot the game moves it alone: 0. While a frame is held: whatever puts it on
// that frame of the gun's own curve, which can be less than nothing.
float SlideBack(int gun, float game_back);
// The holsters' hook on the player's character, once a game tick, on the game's own thread: PLAY SLOW's slowed time.
void GameTick(PPCContext& ctx, uint8_t* base, uint32_t character);
// The shot's hook: the muzzle's place and barrel on the drawn (kicked) gun, taken back to the gun as aimed: the shot's
// line is never moved by the kick (Tefa 2026-12-28: "only the gun as in village").
void ShotLine(float muzzle[3], float barrel[3]);
void AimLine(float muzzle[3], float barrel[3]);   // the same for the red dot (vr_pointers.cpp), without the shot's readouts

}  // namespace dkkick
