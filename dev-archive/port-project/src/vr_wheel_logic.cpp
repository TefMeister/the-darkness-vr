// See vr_wheel_logic.h.
#include "vr_wheel_logic.h"

#include <cmath>

namespace dkwheel {
namespace {
constexpr uint32_t qB = 0x2000u, qY = 0x8000u, qLStick = 0x0040u, qRStick = 0x0080u;
constexpr float kPi = 3.14159265f;

void Rotate(const float q[4], const float v[3], float out[3]) {   // q * v * q^-1
  const float x = q[0], y = q[1], z = q[2], w = q[3];
  const float tx = 2.0f * (y * v[2] - z * v[1]), ty = 2.0f * (z * v[0] - x * v[2]), tz = 2.0f * (x * v[1] - y * v[0]);
  out[0] = v[0] + w * tx + (y * tz - z * ty);
  out[1] = v[1] + w * ty + (z * tx - x * tz);
  out[2] = v[2] + w * tz + (x * ty - y * tx);
}
float Dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// q = yaw about +Y, then pitch about +X (no roll), with the three directions
void Turned(float yaw, float pitch, Place* p) {
  const float cy = std::cos(yaw * 0.5f), sy = std::sin(yaw * 0.5f), cp = std::cos(pitch * 0.5f), sp = std::sin(pitch * 0.5f);
  p->q[0] = cy * sp;
  p->q[1] = sy * cp;
  p->q[2] = -sy * sp;
  p->q[3] = cy * cp;
  const float ex[3] = {1, 0, 0}, ey[3] = {0, 1, 0}, ez[3] = {0, 0, 1};
  Rotate(p->q, ex, p->r);
  Rotate(p->q, ey, p->u);
  Rotate(p->q, ez, p->n);
}

// x, y: how far from the middle, as shares of the radius (x right, y up)
int SliceOf(float x, float y, int n, const Settings& s) {
  if (std::sqrt(x * x + y * y) < s.dead_frac) return -1;
  float a = std::atan2(x, y);      // 0 at the top, growing clockwise as seen
  if (a < 0.0f) a += 2.0f * kPi;
  const float step = 2.0f * kPi / static_cast<float>(n);
  return static_cast<int>(std::floor(a / step + 0.5f)) % n;
}

}  // namespace

OpenOut Opener::Step(const OpenIn& in, const Settings& s) {
  OpenOut o;
  const bool b = (in.buttons & qB) != 0u;
  const bool y = (in.buttons & qY) != 0u, rs = s.stick_click == 1 && (in.buttons & qRStick) != 0u,
             ls = s.stick_click == 1 && (in.buttons & qLStick) != 0u;
  if (!in.in_level) {
    if (open_ != kClosed) { o.cancelled = true; open_ = kClosed; }
    y_counts_ = b_counts_ = false;
  } else if (open_ == kClosed) {
    if (y && !y_was_) { y_counts_ = true; y_since_ = in.now_ms; }
    if (!y) y_counts_ = false;
    if (b && !b_was_) { b_counts_ = true; b_since_ = in.now_ms; }
    if (!b) b_counts_ = false;
    by_b_ = false;
    if (rs && !rs_was_) open_ = kRightGuns;
    else if (b && b_counts_ && s.b_hold_ms > 0 && in.now_ms - b_since_ >= s.b_hold_ms) { open_ = kRightGuns; by_b_ = true; }
    else if (ls && !ls_was_) open_ = kLeftGuns;
    else if (y && y_counts_ && in.now_ms - y_since_ >= s.y_hold_ms) open_ = kPowers;
    if (open_ != kClosed) { o.opened = open_; b_counts_ = false; if (open_ != kPowers) y_counts_ = false; }
  } else {
    if (y && !y_was_) y_counts_ = false;   // Y pressed while a gun wheel is open: not a powers wheel
    const bool let_go = (open_ == kRightGuns && !(by_b_ ? b : rs)) || (open_ == kLeftGuns && !ls) || (open_ == kPowers && !y);
    if (let_go) { o.closed = open_; open_ = kClosed; y_counts_ = false; }
  }
  b_was_ = b; y_was_ = y; rs_was_ = rs; ls_was_ = ls;
  o.open = open_;
  return o;
}

Place PlaceWheel(const float head_p[3], const float head_q[4], const Settings& s) {
  Place p;
  const float back[3] = {0, 0, -1};
  float f[3];
  Rotate(head_q, back, f);
  float yaw = std::atan2(-f[0], -f[2]);
  float pitch = std::asin(f[1] < -1.0f ? -1.0f : f[1] > 1.0f ? 1.0f : f[1]);
  const float lo = s.pitch_min_deg * kPi / 180.0f, hi = s.pitch_max_deg * kPi / 180.0f;
  pitch = pitch < lo ? lo : pitch > hi ? hi : pitch;
  Turned(yaw, pitch, &p);
  for (int i = 0; i < 3; ++i) p.c[i] = head_p[i] - p.n[i] * s.dist_m;
  p.half_m = s.size_m * 0.5f;
  return p;
}

int SliceAt(const Place& p, const float aim[7], int n, const Settings& s, float hit_xy[2]) {
  if (hit_xy) hit_xy[0] = hit_xy[1] = 0.0f;
  if (n < 1) return -1;
  const float back[3] = {0, 0, -1};
  float d[3];
  Rotate(aim + 3, back, d);
  const float denom = Dot(d, p.n);
  if (denom > -0.05f) return -1;   // pointing along the wheel or away from it
  const float co[3] = {p.c[0] - aim[0], p.c[1] - aim[1], p.c[2] - aim[2]};
  const float t = Dot(co, p.n) / denom;
  if (t <= 0.0f) return -1;        // the wheel is behind the controller
  float h[3];
  for (int i = 0; i < 3; ++i) h[i] = aim[i] + d[i] * t - p.c[i];
  const float x = Dot(h, p.r) / p.half_m, y = Dot(h, p.u) / p.half_m;
  if (hit_xy) { hit_xy[0] = x; hit_xy[1] = y; }
  return SliceOf(x, y, n, s);
}

Place PlaceAtHand(const float head_p[3], const float head_q[4], const float hand_p[3], const Settings& s) {
  Place p;
  float d[3] = {hand_p[0] - head_p[0], hand_p[1] - head_p[1], hand_p[2] - head_p[2]};
  const float flat = std::sqrt(d[0] * d[0] + d[2] * d[2]), len = std::sqrt(flat * flat + d[1] * d[1]);
  if (len < 0.05f) {               // no hand to speak of: in front of the head, picked from there
    p = PlaceWheel(head_p, head_q, s);
    for (int i = 0; i < 3; ++i) p.hand[i] = hand_p[i];
    return p;
  }
  float yaw = std::atan2(-d[0], -d[2]);
  if (flat < 0.10f) {              // right under the chin or over the head: its way round is the head's
    const float back[3] = {0, 0, -1};
    float f[3];
    Rotate(head_q, back, f);
    yaw = std::atan2(-f[0], -f[2]);
  }
  Turned(yaw, std::atan2(d[1], flat), &p);
  const float dist = len < s.near_m ? s.near_m : len;
  for (int i = 0; i < 3; ++i) {
    p.c[i] = head_p[i] + d[i] / len * dist;
    p.hand[i] = hand_p[i];
  }
  p.half_m = s.size_m * 0.5f;
  return p;
}

int SliceByHand(const Place& p, const float hand_p[3], int n, const Settings& s, float hit_xy[2]) {
  const float m[3] = {hand_p[0] - p.hand[0], hand_p[1] - p.hand[1], hand_p[2] - p.hand[2]};
  const float x = Dot(m, p.r) / p.half_m, y = Dot(m, p.u) / p.half_m;
  if (hit_xy) { hit_xy[0] = x; hit_xy[1] = y; }
  return n < 1 ? -1 : SliceOf(x, y, n, s);
}

}  // namespace dkwheel
