// See vr_holster_logic.h.
#include "vr_holster_logic.h"

#include <cmath>

namespace dkhol {
namespace {
constexpr float kFlatMin = 0.15f;   // the head's forward this flat or less (looking almost straight down): keep the last turn
}  // namespace

const char* SpotName(int spot) {
  switch (spot) {
    case kRightHip: return "right hip";
    case kRightShoulder: return "right shoulder";
    case kLeftShoulder: return "left shoulder";
    case kLeftHip: return "left hip";
    case kRightBack: return "right back";
    default: return "none";
  }
}

Place FromHead(const float head_p[3], const float q[4], const float hand_p[3], float* last_yaw) {
  // the head's forward = q * (0, 0, -1)
  const float x = q[0], y = q[1], z = q[2], w = q[3];
  const float fx = -(2.0f * (x * z + w * y));
  const float fz = -(1.0f - 2.0f * (x * x + y * y));
  const float flat = std::sqrt(fx * fx + fz * fz);
  float yaw = *last_yaw;                       // 0 = looking along -Z; + = turned to the right
  if (flat >= kFlatMin) yaw = std::atan2(fx, -fz);
  *last_yaw = yaw;
  const float f[3] = {std::sin(yaw), 0.0f, -std::cos(yaw)};   // flat forward
  const float r[3] = {std::cos(yaw), 0.0f, std::sin(yaw)};    // flat right
  const float d[3] = {hand_p[0] - head_p[0], hand_p[1] - head_p[1], hand_p[2] - head_p[2]};
  return Place{d[0] * r[0] + d[2] * r[2], d[1], d[0] * f[0] + d[2] * f[2]};
}

void ToRoom(const float head_p[3], const float q[4], const Place& place, float out[3]) {
  float yaw = 0.0f;
  const float zero[3] = {head_p[0], head_p[1], head_p[2]};
  FromHead(head_p, q, zero, &yaw);                           // only for the head's flat yaw
  const float f[3] = {std::sin(yaw), 0.0f, -std::cos(yaw)};   // flat forward
  const float r[3] = {std::cos(yaw), 0.0f, std::sin(yaw)};    // flat right
  for (int i = 0; i < 3; ++i) out[i] = head_p[i] + place.right_m * r[i] + place.forward_m * f[i];
  out[1] += place.up_m;
}

Out Holsters::Step(const In& in, const Settings& s) {
  Out o{};
  const Place p = FromHead(in.head_p, in.head_q, in.hand_p, &yaw_);
  int nearest = kNoSpot;
  for (int k = 0; k < kSpots; ++k) {
    const float a = p.right_m - s.spot[k].right_m, b = p.up_m - s.spot[k].up_m, c = p.forward_m - s.spot[k].forward_m;
    o.dist_m[k] = std::sqrt(a * a + b * b + c * c);
    if (nearest == kNoSpot || o.dist_m[k] < o.dist_m[nearest]) nearest = k;
  }
  if (inside_ != kNoSpot && o.dist_m[inside_] > s.leave_m) inside_ = kNoSpot;
  if (inside_ == kNoSpot && o.dist_m[nearest] <= s.enter_m) inside_ = nearest;
  o.inside = inside_;
  o.pressed = (in.grip && !grip_was_) ? inside_ : kNoSpot;
  grip_was_ = in.grip;
  return o;
}

}  // namespace dkhol
