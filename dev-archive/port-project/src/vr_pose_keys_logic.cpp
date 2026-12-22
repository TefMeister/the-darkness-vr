// vr_pose_keys_logic.cpp -- see vr_pose_keys_logic.h: the fingers per key of a part's move, blended at the frame.

#include "vr_pose_keys_logic.h"

#include <cmath>

namespace dkpk {

namespace {
constexpr float kNearSame = 0.9995f;   // two turns this close: straight blend (the arc's formula divides by ~0)

void Slerp(const float a[4], const float b_in[4], float k, float out[4]) {
  float b[4] = {b_in[0], b_in[1], b_in[2], b_in[3]};
  float dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
  if (dot < 0.0f) {   // the short way round
    dot = -dot;
    for (float& v : b) v = -v;
  }
  float wa = 1.0f - k, wb = k;
  if (dot < kNearSame) {
    const float angle = std::acos(dot), s = std::sin(angle);
    wa = std::sin((1.0f - k) * angle) / s;
    wb = std::sin(k * angle) / s;
  }
  float len = 0.0f;
  for (int i = 0; i < 4; ++i) {
    out[i] = wa * a[i] + wb * b[i];
    len += out[i] * out[i];
  }
  len = std::sqrt(len);
  if (len < 1e-8f) { out[0] = out[1] = out[2] = 0.0f; out[3] = 1.0f; return; }
  for (int i = 0; i < 4; ++i) out[i] /= len;
}
}  // namespace

void QuatOf(const std::array<float, 3>& e, float q[4]) {
  const float cx = std::cos(e[0] * 0.5f), sx = std::sin(e[0] * 0.5f);
  const float cy = std::cos(e[1] * 0.5f), sy = std::sin(e[1] * 0.5f);
  const float cz = std::cos(e[2] * 0.5f), sz = std::sin(e[2] * 0.5f);
  q[0] = sx * cy * cz - cx * sy * sz;
  q[1] = cx * sy * cz + sx * cy * sz;
  q[2] = cx * cy * sz - sx * sy * cz;
  q[3] = cx * cy * cz + sx * sy * sz;
}

std::array<float, 3> EulerOf(const float q[4]) {
  const float x = q[0], y = q[1], z = q[2], w = q[3];
  float s = 2.0f * (w * y - z * x);
  s = s > 1.0f ? 1.0f : (s < -1.0f ? -1.0f : s);
  return {std::atan2(2.0f * (w * x + y * z), 1.0f - 2.0f * (x * x + y * y)), std::asin(s),
          std::atan2(2.0f * (w * z + x * y), 1.0f - 2.0f * (y * y + z * z))};
}

bool Blend(const std::vector<KeyPose>& keys, float frame, Joints* out, int* lo_at, int* hi_at, float* k) {
  const KeyPose* lo = nullptr;
  const KeyPose* hi = nullptr;
  for (const KeyPose& key : keys) {
    if (key.joints.empty()) continue;
    if (static_cast<float>(key.at) <= frame) lo = &key;
    if (static_cast<float>(key.at) >= frame && hi == nullptr) hi = &key;
  }
  if (lo == nullptr) lo = hi;
  if (lo == nullptr) return false;
  if (hi == nullptr || hi->at <= lo->at) hi = lo;
  const float share = hi == lo ? 0.0f : (frame - static_cast<float>(lo->at)) / static_cast<float>(hi->at - lo->at);
  if (lo_at) *lo_at = lo->at;
  if (hi_at) *hi_at = hi->at;
  if (k) *k = share;
  for (const auto& kv : lo->joints) {
    const auto other = hi->joints.find(kv.first);
    if (hi == lo || other == hi->joints.end()) { (*out)[kv.first] = kv.second; continue; }
    float a[4], b[4], q[4];
    QuatOf(kv.second, a);
    QuatOf(other->second, b);
    Slerp(a, b, share, q);
    (*out)[kv.first] = EulerOf(q);
  }
  if (hi != lo)
    for (const auto& kv : hi->joints)
      if (!lo->joints.count(kv.first)) (*out)[kv.first] = kv.second;
  return true;
}

void EaseStep(Ease* e, const std::array<float, 3>& target, float now_s, float ease_s, bool same_move) {
  if (e->to != target) {
    if (!same_move) {   // another pose: from what is shown
      e->from = e->shown;
      e->at_s = now_s;
    }
    e->to = target;
  }
  float t = ease_s > 0.0f ? (now_s - e->at_s) / ease_s : 1.0f;
  t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
  t = t * t * (3.0f - 2.0f * t);
  for (int i = 0; i < 3; ++i) e->shown[i] = e->from[i] + (e->to[i] - e->from[i]) * t;
}

}  // namespace dkpk
