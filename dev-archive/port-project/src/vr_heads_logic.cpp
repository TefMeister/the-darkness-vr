// See vr_heads_logic.h.
#include "vr_heads_logic.h"

#include <cmath>

namespace dkheads {

namespace {

constexpr float kTiny = 1.0e-4f;
constexpr float kStepMax = 1.0f / 120.0f;   // the spring is stepped at most this far at a time
constexpr float kDtMax = 0.1f;              // a longer gap (a load, a pause) is not swung through

// One contact: a ball at `at` (radius r) against a hand; the push lands on chain joint k.
void Contact(const float at[3], float r, const float hand[3], int k, const Settings& s, float target[kChain][3],
             int* joint, float* depth) {
  float d[3] = {at[0] - hand[0], at[1] - hand[1], at[2] - hand[2]};
  const float dist = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  const float over = r + s.hand_r - dist;
  if (over <= 0.0f) return;
  if (dist < kTiny) { d[0] = 0.0f; d[1] = 0.0f; d[2] = 1.0f; } else { for (float& v : d) v /= dist; }
  if (over > *depth) { *depth = over; *joint = k; }
  for (int j = 0; j < kChain; ++j) {
    // the root's end follows less and less (joint 0 = bone 1 stays put), everything beyond the touched joint whole
    float w = 1.0f;
    if (j < k) { const float t = static_cast<float>(j) / static_cast<float>(k); w = t * t; }
    if (k == 0) w = j == 0 ? 0.0f : 1.0f;
    for (int c = 0; c < 3; ++c) target[j][c] += w * over * s.gain * d[c];
  }
}

}  // namespace

int ChainOf(int bone) {
  if (bone <= 0 || bone >= kMaxBones) return -1;
  if (bone <= kHeadBone) return bone - 1;
  switch (bone) {
    case 35: return 3 - 1;
    case 36: return 6 - 1;
    case 37: return 8 - 1;
    case 38: return 10 - 1;
    case 46: return 1 - 1;
    default: return kHeadBone - 1;   // everything else hangs on the head
  }
}

void Target(const In& in, const Settings& s, float target[kChain][3], int* joint, float* depth) {
  for (int j = 0; j < kChain; ++j)
    for (int c = 0; c < 3; ++c) target[j][c] = 0.0f;
  *joint = -1;
  *depth = 0.0f;
  for (int h = 0; h < 2; ++h) {
    if (!in.hand[h]) continue;
    for (int j = 1; j < kChain - 1; ++j) Contact(in.joint[j], s.neck_r, in.hand_pt[h], j, s, target, joint, depth);
    Contact(in.joint[kChain - 1], s.head_r, in.hand_pt[h], kChain - 1, s, target, joint, depth);
    Contact(in.snout, s.head_r, in.hand_pt[h], kChain - 1, s, target, joint, depth);
  }
  for (int j = 0; j < kChain; ++j) {   // never further than max_push
    const float len = std::sqrt(target[j][0] * target[j][0] + target[j][1] * target[j][1] + target[j][2] * target[j][2]);
    if (len > s.max_push)
      for (int c = 0; c < 3; ++c) target[j][c] *= s.max_push / len;
  }
}

Out Step(const In& in, const Settings& s, State* st) {
  Out o{};
  float target[kChain][3];
  Target(in, s, target, &o.joint, &o.depth);
  o.touching = o.joint >= 0;
  o.touched = o.touching && !st->touching;
  st->touching = o.touching;

  // the hold: the head stays shied away a moment after the hand has left, then the spring takes it back
  const float dt_hold = in.dt < 0.0f ? 0.0f : (in.dt > kDtMax ? kDtMax : in.dt);
  if (o.touching) {
    for (int j = 0; j < kChain; ++j)
      for (int c = 0; c < 3; ++c) st->held[j][c] = target[j][c];
    st->hold_left = s.hold;
  } else if (st->hold_left > 0.0f) {
    for (int j = 0; j < kChain; ++j)
      for (int c = 0; c < 3; ++c) target[j][c] = st->held[j][c];
    st->hold_left -= dt_hold;
  }
  const bool active = o.touching || st->hold_left > 0.0f;
  if (active && !st->active) st->peak = 0.0f;
  o.ended = st->active && !active;
  st->active = active;

  float left = in.dt < 0.0f ? 0.0f : (in.dt > kDtMax ? kDtMax : in.dt);
  while (left > 0.0f) {
    const float h = left > kStepMax ? kStepMax : left;
    left -= h;
    for (int j = 0; j < kChain; ++j)
      for (int c = 0; c < 3; ++c) {
        st->vel[j][c] += (s.stiff * (target[j][c] - st->off[j][c]) - s.damp * st->vel[j][c]) * h;
        st->off[j][c] += st->vel[j][c] * h;
      }
  }
  for (int j = 0; j < kChain; ++j) {
    float len = 0.0f;
    for (int c = 0; c < 3; ++c) len += st->off[j][c] * st->off[j][c];
    len = std::sqrt(len);
    if (len > s.max_push)
      for (int c = 0; c < 3; ++c) st->off[j][c] *= s.max_push / len;
    for (int c = 0; c < 3; ++c) o.off[j][c] = st->off[j][c];
  }
  {
    const float* h = st->off[kChain - 1];
    const float len = std::sqrt(h[0] * h[0] + h[1] * h[1] + h[2] * h[2]);
    if (len > st->peak) st->peak = len;
  }
  o.peak = st->peak;
  return o;
}

}  // namespace dkheads
