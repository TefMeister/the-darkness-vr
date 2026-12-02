// See vr_body_touch_logic.h.
#include "vr_body_touch_logic.h"

#include <cmath>

namespace dktouch {

namespace {

constexpr float kTiny = 1.0e-5f;

float Dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// Push p out of a ball (centre c, radius r + the hand's). True = it was inside.
bool OutOfBall(const float c[3], float r, float p[3], const float away_if_centred[3]) {
  float d[3] = {p[0] - c[0], p[1] - c[1], p[2] - c[2]};
  const float len = std::sqrt(Dot(d, d));
  if (len >= r) return false;
  if (len < kTiny) {
    for (int i = 0; i < 3; ++i) p[i] = c[i] + r * away_if_centred[i];
  } else {
    for (int i = 0; i < 3; ++i) p[i] = c[i] + d[i] * (r / len);
  }
  return true;
}

// Push p out of a capsule a-b of radius r.
bool OutOfCapsule(const float a[3], const float b[3], float r, float p[3], const float away_if_centred[3]) {
  float c[3];
  Closest(a, b, p, c);
  return OutOfBall(c, r, p, away_if_centred);
}

float Dist(const float a[3], const float b[3]) {
  const float d[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
  return std::sqrt(Dot(d, d));
}

}  // namespace

void Closest(const float a[3], const float b[3], const float p[3], float out[3]) {
  const float ab[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
  const float ap[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
  const float len2 = Dot(ab, ab);
  float t = len2 > kTiny ? Dot(ap, ab) / len2 : 0.0f;
  t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
  for (int i = 0; i < 3; ++i) out[i] = a[i] + t * ab[i];
}

Out Step(const In& in, const Settings& s) {
  Out o{};
  for (int h = 0; h < 2; ++h)
    for (int i = 0; i < 3; ++i) o.pt[h][i] = in.pt[h][i];

  // the body's frame: up, and the view's forward laid flat on the body's level
  float fwd[3] = {in.fwd[0], in.fwd[1], in.fwd[2]};
  const float along = Dot(fwd, in.up);
  for (int i = 0; i < 3; ++i) fwd[i] -= along * in.up[i];
  float fl = std::sqrt(Dot(fwd, fwd));
  if (fl < kTiny) { fwd[0] = 1.0f; fwd[1] = 0.0f; fwd[2] = 0.0f; fl = 1.0f; }   // looking straight up or down
  for (float& v : fwd) v /= fl;
  float head[3], top[3], bottom[3];
  for (int i = 0; i < 3; ++i) {
    head[i] = in.eye[i] - s.head_back * fwd[i];
    top[i] = in.eye[i] - s.chest_back * fwd[i] - s.chest_top * in.up[i];
    bottom[i] = in.eye[i] - s.chest_back * fwd[i] - s.chest_bottom * in.up[i];
  }

  auto against_body = [&](int h) {
    if (s.body != 1) return;
    if (OutOfBall(head, s.head_r + s.hand_r, o.pt[h], fwd)) o.hit[h] |= kHead;
    if (OutOfCapsule(top, bottom, s.chest_r + s.hand_r, o.pt[h], fwd)) o.hit[h] |= kChest;
  };

  // 1. the right hand against the body (the gun rides on it)
  if (in.hand[1]) against_body(1);

  // 2. the free left hand: the body, the right hand, the gun, twice over
  if (in.hand[0] && !in.left_docked) {
    float ga[3], gb[3];
    for (int i = 0; i < 3; ++i) {
      ga[i] = o.pt[1][i];
      gb[i] = o.pt[1][i];
      for (int k = 0; k < 3; ++k) {
        ga[i] += s.gun_a[k] * in.right_ax[k][i];
        gb[i] += s.gun_b[k] * in.right_ax[k][i];
      }
    }
    for (int pass = 0; pass < 2; ++pass) {
      against_body(0);
      if (s.hands == 1 && in.hand[1] && OutOfBall(o.pt[1], 2.0f * s.hand_r, o.pt[0], in.right_ax[0]))
        o.hit[0] |= kOtherHand;
      if (s.gun == 1 && in.hand[1] && in.gun && OutOfCapsule(ga, gb, s.gun_r + s.hand_r, o.pt[0], in.right_ax[2]))
        o.hit[0] |= kGun;
    }
  }
  for (int h = 0; h < 2; ++h) o.push[h] = Dist(o.pt[h], in.pt[h]);
  return o;
}

}  // namespace dktouch
