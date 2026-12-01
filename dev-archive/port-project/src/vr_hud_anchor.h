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
//
// Tefa 2026-12-01, after the hop was built: "it should smoothy just lag behind all the time, the jump right now isn't
// good". So the default is now FOLLOW: `hop_deg` 0 means no still zone and no lock; every frame the panel eases toward
// the head's yaw with time constant `tau_s`, so it always trails a little behind a turn and catches up smoothly.
// The hop above stays available by setting `hop_deg` above 0 (bridge `hud.hop`).
#pragma once

namespace dkhud {

struct AnchorSettings {
  float hop_deg = 0.0f;     // 0 = follow all the time (Tefa 2026-12-01); above 0: the head this far off starts a hop
  float tau_s = 0.30f;      // the easing's time constant: the panel trails a turn and settles in about 1 s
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
