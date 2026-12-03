// See vr_two_hand_logic.h.
#include "vr_two_hand_logic.h"

#include <cmath>

namespace dktwo {

namespace {

constexpr float kTiny = 1.0e-6f;

float Dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
void Cross(const float a[3], const float b[3], float o[3]) {
  o[0] = a[1] * b[2] - a[2] * b[1];
  o[1] = a[2] * b[0] - a[0] * b[2];
  o[2] = a[0] * b[1] - a[1] * b[0];
}
bool Unit(float v[3]) {
  const float l = std::sqrt(Dot(v, v));
  if (l < kTiny) return false;
  for (int i = 0; i < 3; ++i) v[i] /= l;
  return true;
}
// v turned by the smallest turn that takes unit a onto unit b (Rodrigues)
void Turn(const float a[3], const float b[3], const float v[3], float o[3]) {
  float k[3];
  Cross(a, b, k);
  const float s = std::sqrt(Dot(k, k));   // sin
  const float c = Dot(a, b);              // cos
  if (s < kTiny) {
    if (c > 0.0f) { for (int i = 0; i < 3; ++i) o[i] = v[i]; return; }
    // opposite: half a turn about any axis square to a
    float p[3] = {1.0f, 0.0f, 0.0f};
    constexpr float kNearlyAlongX = 0.9f;   // the line lies this much along x: take y as the helper axis instead
    if (std::fabs(a[0]) > kNearlyAlongX) { p[0] = 0.0f; p[1] = 1.0f; }
    Cross(a, p, k);
    Unit(k);
    const float d = Dot(k, v);
    for (int i = 0; i < 3; ++i) o[i] = 2.0f * d * k[i] - v[i];
    return;
  }
  for (int i = 0; i < 3; ++i) k[i] /= s;
  float kv[3];
  Cross(k, v, kv);
  const float kd = Dot(k, v);
  for (int i = 0; i < 3; ++i) o[i] = v[i] * c + kv[i] * s + k[i] * kd * (1.0f - c);
}

}  // namespace

bool LongKind(uint32_t vtable, bool gun_too) {
  if (vtable == kVtShotGun || vtable == kVtShotGunPit || vtable == kVtRifle || vtable == kVtMiniGun) return true;
  return gun_too && vtable == kVtGun;
}

bool Aim(const float right_pt[3], const float ax[3][3], const float left_pt[3], const float grip_spot[3],
         const Settings& s, float out[3][3]) {
  float to[3] = {left_pt[0] - right_pt[0], left_pt[1] - right_pt[1], left_pt[2] - right_pt[2]};
  const float len = std::sqrt(Dot(to, to));
  if (len < s.min_sep || !Unit(to)) return false;
  // the front grip in the gun's rows at the hands' distance: the side and height of the grip spot, the rest ahead
  const float side = grip_spot[kRight], up = grip_spot[kUp];
  const float ahead2 = len * len - side * side - up * up;
  const float back = ahead2 > 0.0f ? -std::sqrt(ahead2) : 0.0f;
  float grip[3];
  for (int i = 0; i < 3; ++i) grip[i] = side * ax[kRight][i] + back * ax[kBack][i] + up * ax[kUp][i];
  if (!Unit(grip)) return false;
  for (int r = 0; r < 3; ++r) Turn(grip, to, ax[r], out[r]);
  return true;
}

void LongGripSpot(const float right_pt[3], const float ax[3][3], const float left_pt[3], const float grip_spot[3],
                  const Settings& s, float out_spot[3]) {
  const float d[3] = {left_pt[0] - right_pt[0], left_pt[1] - right_pt[1], left_pt[2] - right_pt[2]};
  float back = Dot(d, ax[kBack]);
  if (back < s.back_min) back = s.back_min;
  if (back > s.back_max) back = s.back_max;
  out_spot[kRight] = grip_spot[kRight];
  out_spot[kBack] = back;
  out_spot[kUp] = grip_spot[kUp];
}

}  // namespace dktwo
