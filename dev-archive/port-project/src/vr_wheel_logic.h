// The Darkness VR: the weapon and power wheels, the pure part (2026-12-01, DRK-021). No SDK; tests/wheel/.
//
// Tefa 2026-12-01: "what we need is a weapon wheel of some sort, instead of the left thumb rest and rs directions ...
// same for darkness powers"; "Rthumb down for right hand guns, point and let go, left thumb down for left hand guns,
// hold Y for Darkness powers, choose with right controller point and let go - the selected one has to light up or
// something"; "there is no dodge or sprint in this game, so we can use left and right thumb click- hold for weapon
// wheel to come out".
//
// So:
//   B held (kBHold, 2026-12-25, DRK-046: every game's weapon wheel) = the right hand's gun wheel; let go = take the lit slice
//   the sticks clicked in and held = the first way in (2026-12-01), OFF since 2026-12-28 (DRK-085, Tefa: "LS and RS press should not
//   bring up the weapon wheel anymore"); stick_click 1 = back: right = the same wheel, left = the left hand's gun wheel
//   Y held (kYWheelHoldMs)           = the Darkness powers wheel (a quicker Y is still the Darkness out / in)
// 2026-12-28 (DRK-086, Tefa: "the weapon wheel needs to pop up around the hand that is pressed, so hand starts out in the
// middle of it"): the wheel opens round that hand, facing the eyes, and the hand moved out of the middle lights the slice on
// that side (at_hand 1). at_hand 0 = as before: in front of the head, the pointing ray picks. Slice 0 at the top, clockwise.
// The middle lights nothing: letting go there keeps what is in hand. One wheel at a time; leaving the level closes it without
// a pick. Everything here is in the headset's own room (the picture hangs there), NOT turned back by the body's own turn:
// that was why the wheel stood where the room was once centred (DRK-071, DRK-074).
#pragma once
#include <cstdint>

namespace dkwheel {

enum Kind : int { kClosed = -1, kRightGuns = 0, kLeftGuns = 1, kPowers = 2 };

struct Settings {
  int32_t stick_click = 0;     // 1 = the sticks clicked in open the gun wheels too
  int32_t b_hold_ms = 250;     // B held this long opens the right hand's gun wheel (DRK-046; 0 = B never does)
  int32_t y_hold_ms = 300;     // Y held this long opens the powers wheel (shorter = the Darkness out / in)
  int32_t at_hand = 1;         // 1 = the wheel round the hand that opened it, picked by moving the hand (DRK-086)
  float near_m = 0.30f;        // ... but never nearer to the eyes than this (the picture only; the hand still counts from where it was)
  float dist_m = 0.45f;        // at_hand 0: the wheel's centre this far in front of the eyes
  float size_m = 0.34f;        // the wheel's width (and height) in the room
  float dead_frac = 0.30f;     // the middle, as a share of the wheel's radius: no slice lit
  float pitch_min_deg = -40.0f, pitch_max_deg = 25.0f;   // the wheel tilts with the head only this far
};

// ---- opening and closing --------------------------------------------------------------------------------------

struct OpenIn {
  uint32_t buttons = 0;   // the raw bits (vr_quest_controls.h: B 0x2000, Y 0x8000, left stick click 0x0040, right 0x0080)
  int64_t now_ms = 0;
  bool in_level = false;
};
struct OpenOut {
  Kind open = kClosed;      // the wheel open after this step
  Kind opened = kClosed;    // the wheel that opened in this step
  Kind closed = kClosed;    // the wheel that closed in this step by its button let go (take the lit slice)
  bool cancelled = false;   // a wheel closed because the level ended (no pick)
};

class Opener {
 public:
  OpenOut Step(const OpenIn& in, const Settings& s);
  Kind open() const { return open_; }

 private:
  Kind open_ = kClosed;
  bool y_was_ = false, rs_was_ = false, ls_was_ = false;
  bool y_counts_ = false;   // this Y press began while every wheel was shut
  int64_t y_since_ = 0;
  bool b_was_ = false, b_counts_ = false;   // the same for B
  bool by_b_ = false;       // the gun wheel open now was opened by B: B let go closes it
  int64_t b_since_ = 0;
};

// ---- where it hangs and what is pointed at ---------------------------------------------------------------------

struct Place {
  float c[3] = {0, 0, -0.45f};               // the centre, OpenXR local space (metres)
  float q[4] = {0, 0, 0, 1};                 // its turn (x y z w); +Z faces the head
  float r[3] = {1, 0, 0}, u[3] = {0, 1, 0}, n[3] = {0, 0, 1};   // right, up, toward the head
  float half_m = 0.17f;                      // the radius in the room
  float hand[3] = {0, 0, 0};                 // at_hand: where the hand was when it opened
};

// The wheel in front of the head: turned like the head without its roll, its tilt held within the settings.
Place PlaceWheel(const float head_p[3], const float head_q[4], const Settings& s);

// The slice (0 .. n-1, 0 at the top, clockwise as seen) the pointing ray crosses, or -1 (the middle, pointing away,
// or n < 1). aim: position x y z, orientation x y z w; the ray is the pose's -Z. hit_xy (optional): where it crossed,
// as a share of the radius (x right, y up).
int SliceAt(const Place& p, const float aim[7], int n, const Settings& s, float hit_xy[2] = nullptr);

// The wheel round a hand: facing the eyes, upright, on the line from the eyes to the hand.
Place PlaceAtHand(const float head_p[3], const float head_q[4], const float hand_p[3], const Settings& s);
// The slice on the side the hand has moved to since it opened, or -1 (still in the middle, or n < 1).
int SliceByHand(const Place& p, const float hand_p[3], int n, const Settings& s, float hit_xy[2] = nullptr);

}  // namespace dkwheel
