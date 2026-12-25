// The Quest controllers as the game's pad, Tefa's layout of 2026-11-14 (job 1 of
// dev-archive/design/2026-11-14-quest-controls-design.md). Pure logic, no SDK: one sample of the controllers in,
// one pad state out. vr_bridge.cpp's pad driver calls Step once per read; tests/test_quest_controls.cpp covers it.
#pragma once
#include <cstdint>

namespace dkqc {

// buttons: the raw bits from rex_xr_sample_buttons (A 0x1000, B 0x2000, X 0x4000, Y 0x8000, menu 0x0010,
// left stick click 0x0040, right stick click 0x0080, grips 0x0100 / 0x0200, left thumb rest 0x0400).
// ax: [0] left trigger, [1] right trigger, [2,3] left stick, [4,5] right stick.
struct QuestIn {
  uint32_t buttons;
  float ax[6];
  bool in_level;
  int64_t now_ms;
  // The Darkness: 1 out, 0 put away, -1 not known (no fresh reading). From the player's ClientData + 0x1DF0, bits
  // 0x00300000 (found live 2026-11-14, vr_hand_pose.cpp NoteDarkness).
  int darkness;
  // 2026-11-29 (DRK-004): one gun. The left-hand gun is not drawn, so the left grip + left trigger fires nothing
  // (the grip docks the left hand on the right-hand gun instead, vr_one_gun.cpp).
  bool one_gun;
  // 2026-12-01 (DRK-021): the weapon and power wheels (vr_wheels.cpp). With them on, the left thumb rest picker is off
  // and Y is decided on letting go: a quicker Y than y_hold_ms is the Darkness out / in (LB), a longer one is the
  // powers wheel's. wheel_open: the wheel open now (-1 none, 0 right guns, 1 left guns, 2 powers): while one is open
  // nothing fires, and with the right or powers wheel the right stick neither turns nor jumps / crouches.
  bool wheels = false;
  int wheel_open = -1;
  int64_t y_hold_ms = 300;
  // 2026-12-03 (DRK-025): B ejects the magazine of the pistol in hand (vr_hand_reload.cpp sees the press itself). While
  // true, B in a level sends the game nothing (its own reload never swapped the pistols: port b053, 2026-11-30).
  // 2026-12-25 (DRK-046): B held opens the gun wheel, so with the wheels on the eject waits for B let go (PadOut::eject);
  // a B that saw a wheel open does neither.
  bool b_ejects = false;
};

// buttons: XInput bits. Sticks -1..1, triggers 0..1. The left stick is handed through untouched (the caller turns it
// by the head's yaw); in a level ry is always 0 (the head looks up and down, not the stick).
struct PadOut {
  uint16_t buttons;
  float lt, rt, lx, ly, rx, ry;
  bool eject = false;            // this step only: B asks for the magazine out (in.b_ejects)
};

class QuestControls {
 public:
  PadOut Step(const QuestIn& in);
  // B as the level may count it: a B that was already down when the level came back (it closed the menu) is spent until
  // it is let go (DC-001, 2026-12-24). Step uses it too; asking twice for one reading changes nothing.
  bool LevelB(uint32_t buttons, bool in_level);

 private:
  enum Flick { kNone, kUp, kDown, kLeft, kRight };
  Flick flick_ = kNone;          // the right-stick direction being held (cone + reach), or none
  int64_t flick_since_ = 0;
  bool dpad_sent_ = false;       // the thumb-rest pick already pressed for this push
  bool menu_was_ = false, start_sent_ = false;
  int64_t menu_since_ = 0;
  bool b_was_ = false;
  bool b_spent_ = false;
  bool y_was_ = false, y_counts_ = false;   // 2026-12-01: Y decided on letting go (wheels on)
  int64_t y_since_ = 0;
  int y_reads_ = 0;
  int64_t b_since_ = 0;
  bool b_wheel_ = false;         // a wheel was open during this B press
  int back_reads_ = 0, b_reads_ = 0, dpad_reads_ = 0;
  uint16_t dpad_bit_ = 0;
};

}  // namespace dkqc
