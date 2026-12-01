// See vr_hud_anchor.h.
#include "vr_hud_anchor.h"

#include <cmath>

namespace dkhud {

float WrapDeg(float d) {
  d = std::fmod(d, 360.0f);
  if (d > 180.0f) d -= 360.0f;
  if (d <= -180.0f) d += 360.0f;
  return d;
}

float Anchor::Step(float head, float dt, const AnchorSettings& s) {
  if (!have_) {
    have_ = true;
    hopping_ = false;
    yaw_ = head;
    return yaw_;
  }
  const float off = WrapDeg(head - yaw_);
  if (s.hop_deg <= 0.0f) {  // follow: ease toward the head every frame, never lock
    const float k = dt > 0.0f && s.tau_s > 0.0f ? 1.0f - std::exp(-dt / s.tau_s) : 1.0f;
    yaw_ = WrapDeg(yaw_ + off * k);
    return yaw_;
  }
  if (!hopping_ && std::fabs(off) > s.hop_deg) hopping_ = true;
  if (hopping_) {
    const float k = dt > 0.0f && s.tau_s > 0.0f ? 1.0f - std::exp(-dt / s.tau_s) : 1.0f;
    yaw_ = WrapDeg(yaw_ + off * k);
    if (std::fabs(WrapDeg(head - yaw_)) <= s.lock_deg) {
      yaw_ = head;
      hopping_ = false;
    }
  }
  return yaw_;
}

}  // namespace dkhud
