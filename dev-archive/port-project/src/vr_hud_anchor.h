// The Darkness VR: where the HUD panel hangs in the room (2026-11-30, DRK-020). Pure logic, no SDK; tests/hud_anchor/.
//
// Tefa 2026-11-30: "get hud to center and then not follow head without any lag, rather stay put up and down and only
// move left and right when the headset moves more than 30 degrees each way - then smoothly but quickly hop to the
// position of the headset and when it locks to the new position, then move again only when head is moved past 30
// degrees left or right".
//
// So: the panel's heading (yaw) is kept in the room; up / down it never moves (a fixed pitch). While the head's yaw is
// within `hop_deg` of the panel's, nothing moves. Past it, the panel eases toward the head's yaw (an exponential
// approach with time constant `tau_s`, so it starts fast and settles smoothly), following the head while it moves, and
// locks again once within `lock_deg`.
#pragma once

namespace dkhud {

struct AnchorSettings {
  float hop_deg = 30.0f;    // the head this far from the panel (left or right) starts a hop
  float tau_s = 0.07f;      // the hop's time constant: about 0.2 s to settle
  float lock_deg = 0.5f;    // within this the hop ends and the panel locks
};

class Anchor {
 public:
  // head_yaw_deg: the head's turn, degrees (+ = right). dt_s: time since the last step. Returns the panel's yaw.
  // The first step (or after Reset) puts the panel straight in front of the head.
  float Step(float head_yaw_deg, float dt_s, const AnchorSettings& s);
  void Reset() { have_ = false; }
  bool hopping() const { return hopping_; }
  float yaw() const { return yaw_; }

 private:
  bool have_ = false;
  bool hopping_ = false;
  float yaw_ = 0.0f;
};

// The shortest signed difference a - b, degrees, in (-180, 180].
float WrapDeg(float a_minus_b);

}  // namespace dkhud
