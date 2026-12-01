// The Darkness VR: the weapon and power wheels in the game (2026-12-01, DRK-021). See vr_wheels.cpp; the pure parts
// are vr_wheel_logic.cpp (opening, placing, pointing) and vr_wheel_draw.cpp (the picture).
#pragma once
#include <cstdint>

namespace dkwheel {

void RegisterVars();
// True while the wheels are on (DK_VR_WHEELS, default 1; bridge wheel.on). With them on, the left thumb rest picker
// is off and Y is decided on letting go (vr_quest_controls.cpp).
bool On();
// Y held this long opens the powers wheel (wheel.y_hold); a quicker Y is the Darkness out / in.
int64_t YHoldMs();
// From the pad thread, with every controller read: runs the wheels. Returns the wheel open now (dkwheel::Kind as an
// int: -1 none, 0 right guns, 1 left guns, 2 powers).
int NotePad(uint32_t raw_buttons, bool xr_ok, bool in_level);
// The pad bits the wheels add on this read (the powers wheel's D-pad steps). Once per pad read, after NotePad.
uint16_t PadBits();

}  // namespace dkwheel
