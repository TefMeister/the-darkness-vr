// See vr_body_turn_logic.h.
#include "vr_body_turn_logic.h"

#include <cmath>

namespace dkbt {
namespace {
constexpr float kDegToRad = 3.14159265f / 180.0f;
constexpr float kRateBlend = 0.05f;          // each new turn-rate reading's share
constexpr float kRateMinStick = 0.4f;        // the rate is learned only from pushes at least this big
constexpr float kRateSane[2] = {20.0f, 1000.0f};

float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
}  // namespace

float Wrap(float deg) {
  while (deg > 180.0f) deg -= 360.0f;
  while (deg < -180.0f) deg += 360.0f;
  return deg;
}

void RoomTurn(float turned_deg, const float in[2], float out[2]) {
  const float a = turned_deg * kDegToRad, c = std::cos(a), s = std::sin(a);
  // about +y by +a: x' = x cos a + z sin a, z' = -x sin a + z cos a
  const float x = in[0], z = in[1];
  out[0] = x * c + z * s;
  out[1] = -x * s + z * c;
}

void RoomTurnBack(float turned_deg, const float in[2], float out[2]) { RoomTurn(-turned_deg, in, out); }

void Body::Reset() {
  have_prev_ = false;
  following_ = false;
  stepping_ = false;
  have_anchor_ = false;
  since_push_ = 1e9f;
  last_rx_ = 0.0f;
}

Out Body::Step(const In& in, const Settings& s) {
  Out out;
  if (!in.in_level) {
    // the room's turn is kept (it is only how the room sits against the world); everything moving stops
    have_prev_ = false;
    following_ = stepping_ = false;
    have_anchor_ = false;
    last_rx_ = 0.0f;
    return out;
  }
  // 1. what the game turned and moved since the last step
  float dyaw = 0.0f, dpos[3] = {0.0f, 0.0f, 0.0f};
  bool moved_ok = false;
  if (have_prev_) {
    dyaw = Wrap(in.game_yaw_deg - prev_yaw_) * s.gsign;
    for (int i = 0; i < 3; ++i) dpos[i] = in.game_pos[i] - prev_pos_[i];
    moved_ok = dpos[0] * dpos[0] + dpos[1] * dpos[1] <= s.teleport_units * s.teleport_units;
    if (std::fabs(dyaw) > s.jump_deg) dyaw = 0.0f;
  }
  have_prev_ = true;
  prev_yaw_ = in.game_yaw_deg;
  for (int i = 0; i < 3; ++i) prev_pos_[i] = in.game_pos[i];
  since_push_ = last_rx_ != 0.0f ? 0.0f : since_push_ + in.dt;
  // our push's turn (and its easing out) is the room's: the view must not take it
  if (!in.user_turn && since_push_ <= s.count_s) turned_ = Wrap(turned_ + dyaw);
  if (std::fabs(last_rx_) >= kRateMinStick && !in.user_turn && in.dt > 0.0f && dyaw != 0.0f) {
    const float r = std::fabs(dyaw) / in.dt / std::fabs(last_rx_);
    if (r >= kRateSane[0] && r <= kRateSane[1]) rate_ = rate_ == 0.0f ? r : rate_ + kRateBlend * (r - rate_);
  }

  // 2. the turn (the head's offset already has this step's room turn in it)
  float rx = 0.0f;
  if (in.head_ok && !in.user_turn) {
    const float off = in.head_off_deg;
    const float dead = in.user_walk ? s.walk_dead_deg : s.dead_deg;   // DRK-082: walking follows the view quickly
    const float lag = in.user_walk ? s.walk_lag_s : s.lag_s;
    if (!following_ && std::fabs(off) > dead) following_ = true;
    if (following_ && std::fabs(off) < s.stop_deg) following_ = false;
    if (following_) {
      const float want = off / (lag > 0.01f ? lag : 0.01f);    // degrees a second
      const float full = rate_ > 0.0f ? rate_ : s.rate_full;
      const float mag = Clamp(std::fabs(want) / full, s.stick_min, s.stick_max);
      rx = (off > 0.0f ? mag : -mag) * s.rsign;
    }
  } else if (in.user_turn) {
    following_ = false;   // the player turns himself; the head's offset is left as it is
  }
  last_rx_ = rx;
  out.rx = rx;
  out.following = following_;

  // 3. the step
  if (!s.step) {
    stepping_ = false;
    have_anchor_ = false;
    step_off_ = 0.0f;
    return out;
  }
  if (!have_anchor_) {
    anchor_[0] = in.neck[0];
    anchor_[1] = in.neck[1];
    have_anchor_ = true;
  }
  if (stepping_ && moved_ok) {   // the anchor follows how far Jackie really went (in the room's own axes)
    const float r_m = (dpos[0] * in.right[0] + dpos[1] * in.right[1]) / s.units_per_m;
    const float f_m = (dpos[0] * in.fwd[0] + dpos[1] * in.fwd[1]) / s.units_per_m;
    const float body[2] = {r_m, -f_m};   // the turned-back room: +x = the body's right, -z = its forward
    float raw[2];
    RoomTurnBack(turned_, body, raw);
    anchor_[0] += raw[0];
    anchor_[1] += raw[1];
  }
  const float off_raw[2] = {in.neck[0] - anchor_[0], in.neck[1] - anchor_[1]};
  float off[2];
  RoomTurn(turned_, off_raw, off);   // into the body's axes
  const float dist = std::sqrt(off[0] * off[0] + off[1] * off[1]);
  step_off_ = dist;
  if (in.user_walk) {
    stepping_ = false;
  } else if (!stepping_ && dist > s.free_m) {
    stepping_ = true;
    step_t_ = 0.0f;
  }
  if (stepping_) {
    step_t_ += in.dt;
    if (dist < s.stop_m) {
      stepping_ = false;
    } else if (step_t_ > s.give_up_s) {
      stepping_ = false;
      anchor_[0] = in.neck[0];
      anchor_[1] = in.neck[1];
    } else {
      out.lx = s.push * off[0] / dist;
      out.ly = s.push * -off[1] / dist;
    }
  }
  out.stepping = stepping_;
  return out;
}

}  // namespace dkbt
