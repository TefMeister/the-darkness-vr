// The Darkness VR: leaning and ducking (2026-12-28, DRK-095). Pure logic, no SDK; vr_lean.cpp feeds it, tests/lean covers it.
//
// The game draws from the head of Jackie's body; until now only the TURN of the real head was laid on it, so its movement in
// the room moved nothing. The lean = how far the real eyes are from where they would be if the player stood on the anchor and
// looked along Jackie's body, in the body's own axes. The eyes swing round the neck when the head only turns: that is part of it.
#pragma once

namespace dklean {

struct Settings {
  float max_flat = 0.30f;    // metres to any side; the game knows nothing of a lean, so this is all that keeps him out of walls
  float max_up = 0.15f;
  float max_down = 0.60f;
  float ease = 0.05f;        // the last metres before a limit slow down instead of stopping dead
  float neck_m = 0.09f;      // the neck behind the eyes (vr_body_turn_logic.h's)
};

struct Lean {
  float right = 0.0f, up = 0.0f, fwd = 0.0f;   // metres along the body's right, the world's up, the body's forward
};

float Limit(float v, float most, float ease);  // v >= 0: itself, then easing into `most`

class Head {
 public:
  void Reset() { have_ = false; }              // the next sample is where he stands
  bool Have() const { return have_; }
  // q, p: the headset as it is in the room (OpenXR, metres; x y z w); turned_deg: how far the room is turned back.
  Lean Step(const float q[4], const float p[3], float turned_deg, const Settings& s);

 private:
  bool have_ = false;
  float neck_[2] = {0, 0}, eye_y_ = 0.0f;      // the anchor: the neck on the floor plan and the eyes' height
};

}  // namespace dklean
