// The Darkness VR: what a Darkness head does when a hand touches it, after it has bent away (vr_heads_logic.cpp):
// it changes colour on any touch (DRK-044), and on a HARDER hit it turns to look at Jackie and hisses (DRK-045).
// Pure logic, no SDK; vr_heads.cpp feeds it, tests/heads_react/ covers it.
//
// Tefa, 2026-12-17: "get that collision with darkness snakes working, with the colour change on touch and looking at
// Jackie and hissing when hit stronger". 2026-12-02: "Both, pushed first" (bend away first, then colour, hiss, anger).
//
// HOW HARD A HIT IS: how fast the hand closed on the head when it touched (world units a second, from the distance
// hand to joint over the last steps). Under `hard_speed`: a touch (colour only). At or over it: a hit (colour, look,
// hiss), then a rest of `rest` seconds in which a further hit of the same head only keeps the colour up.
#pragma once

namespace dkreact {

struct Settings {
  // FIRST GUESSES, every one a live value (heads.*)
  int on = 2;                  // 0 = nothing, 1 = the colour only, 2 = colour, look and hiss
  float hard_speed = 20.0f;    // world units a second (about 0.5 m/s): at or over this a touch is a hit (30 in the runs:
                               // a 1.5 m/s pretend hand read 32, slow ones 1 to 5; 20 itself was not run)
  float rest = 2.5f;           // seconds after a hit before the same head can be hit again
  float hit_window = 0.15f;    // a hit is judged only this long after the hand came to touch: a hand resting in a
                               // swaying head is never a hit (the first run: the head's own sway re-hit it every rest)
  float tint_in = 0.06f;       // seconds for the colour to come up
  float tint_out = 0.9f;       // seconds for it to fade once the hand has left
  float hit_tint = 1.0f;       // the colour's strength on a hit; a touch takes `touch_tint`
  float touch_tint = 0.6f;
  float look_s = 1.8f;         // seconds the head keeps looking at Jackie after a hit
  float look_in = 0.16f;       // seconds to turn to him
  float look_out = 0.6f;       // seconds to turn back
  float look_max = 150.0f;     // degrees the head is turned at most
};

struct In {
  bool touching;               // a hand is inside the head or its neck now
  float closing;               // how fast the nearest hand has been closing on it, world units a second (>= 0)
  float dt;                    // seconds since this head's last step
};

struct State {
  float tint = 0.0f, tint_want = 0.0f;
  float look = 0.0f, look_left = 0.0f, rest_left = 0.0f;
  bool was_touching = false;
  float touch_age = 0.0f;      // seconds since this touch began
};

struct Out {
  float tint;                  // 0 .. 1: how much of the touch colour the head shows now
  float look;                  // 0 .. 1: how far it is turned to Jackie now
  bool hit;                    // this step began a hit (once a hit): start the hiss
  bool touch;                  // this step began a soft touch (once a touch)
  float speed;                 // with hit / touch: the closing speed it was judged by
};

Out Step(const In& in, const Settings& s, State* st);

// The turn that carries the direction `from` onto `to`, `amount` (0 .. 1) of the way and never more than max_deg in
// all: a 3x3 for column vectors (out = R * v), in whatever axes the two directions are given in. Directions need not
// be unit; a zero one, or the two already in line, gives no turn. Opposite directions turn about any line across.
void Turn(const float from[3], const float to[3], float amount, float max_deg, float r[3][3]);

}  // namespace dkreact
