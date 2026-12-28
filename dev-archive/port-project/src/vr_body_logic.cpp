// The Darkness VR: Enhanced VR Presence's Body tab on the port, the rules (2026-12-28, DRK-039). See vr_body_logic.h.
#include "vr_body_logic.h"

#include <cmath>
#include <cstring>

#include "vr_json_mini.h"

namespace dklimbs {

namespace {

constexpr float kPct = 100.0f;
constexpr float kTiny = 1e-6f;
const char* const kPartName[kParts] = {"Shoulder", "UpperArm", "Forearm", "Hand", "Thigh", "Shin"};
// Village's own table (bodyposer.cpp): which numbers a part takes at all
const bool kTakesLength[kParts] = {true, true, true, false, false, false};
const bool kTakesWidth[kParts] = {false, true, true, false, true, true};
const bool kTakesSize[kParts] = {false, true, true, true, false, false};
const bool kLeg[kParts] = {false, false, false, false, true, true};   // no length and no size for these in any build

float Pct(const dkjson::Val& o, const char* key) {
  const float v = dkjson::Num(o, key, 0.0f);
  return v < -kPctMax ? -kPctMax : v > kPctMax ? kPctMax : v;
}
void Line(const float a[3], const float b[3], float d[3]) {   // the unit line a -> b; +X when they are one point
  float l = 0.0f;
  for (int i = 0; i < 3; ++i) { d[i] = b[i] - a[i]; l += d[i] * d[i]; }
  l = std::sqrt(l);
  if (l < kTiny) { d[0] = 1.0f; d[1] = d[2] = 0.0f; return; }
  for (int i = 0; i < 3; ++i) d[i] /= l;
}

}  // namespace

bool Parse(const std::string& text, Body* out) {
  dkjson::Val v;
  if (!dkjson::Parse(text, &v) || v.kind != dkjson::Val::OBJ) return false;
  Body b;
  const dkjson::Val* joints = v.get("joints");
  for (int s = 0; s < 2; ++s)
    for (int p = 0; p < kParts; ++p) {
      const std::string name = std::string(s == 0 ? "L_" : "R_") + kPartName[p];
      const dkjson::Val* j = joints != nullptr ? joints->get(name.c_str()) : nullptr;
      if (j == nullptr || j->kind != dkjson::Val::OBJ) continue;
      if (kTakesLength[p]) b.t[s][p].length = Pct(*j, "length");
      if (kTakesWidth[p]) b.t[s][p].width = Pct(*j, "width");
      if (kTakesSize[p]) b.t[s][p].size = Pct(*j, "size");
      if (kLeg[p]) b.not_done += (Pct(*j, "length") != 0.0f ? 1 : 0) + (Pct(*j, "size") != 0.0f ? 1 : 0);
    }
  *out = b;
  return true;
}

float Across(const Tune& t, Part p) {
  return (kTakesWidth[p] ? 1.0f + t.width / kPct : 1.0f) * (kTakesSize[p] ? 1.0f + t.size / kPct : 1.0f);
}

float Along(const Tune& t, Part p) {   // Village's along(): the hand's size is its own business, not a length
  return (kTakesLength[p] ? 1.0f + t.length / kPct : 1.0f) * (kTakesSize[p] && p != kHand ? 1.0f + t.size / kPct : 1.0f);
}

int NotYet(const Body& b) { return b.not_done; }

Factors ArmOf(const Tune t[kParts]) {
  Factors f;
  f.before = Along(t[kShoulder], kShoulder);
  f.along_root = Along(t[kUpper], kUpper);
  f.across_root = Across(t[kUpper], kUpper);
  f.along_mid = Along(t[kFore], kFore);
  f.across_mid = Across(t[kFore], kFore);
  f.end_size = Across(t[kHand], kHand);
  return f;
}

Factors LegOf(const Tune t[kParts]) {
  Factors f;
  f.across_root = Across(t[kThigh], kThigh);
  f.across_mid = Across(t[kShin], kShin);
  return f;
}

void ScaleRows(const float d[3], float along, float across, float s[3][3]) {
  // across * I + (along - across) * d d^T: symmetric, so rows and columns are the same thing
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) s[i][j] = (i == j ? across : 0.0f) + (along - across) * d[i] * d[j];
}

void Mul(const float a[3][3], const float b[3][3], float out[3][3]) {
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) out[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
}

void Through(const float v[3], const float m[3][3], float out[3]) {
  for (int j = 0; j < 3; ++j) out[j] = v[0] * m[0][j] + v[1] * m[1][j] + v[2] * m[2][j];
}

void MovesOf(const float p_parent[3], const float p_root[3], const float p_mid[3], const float p_end[3],
             const float p_keep[3], const Factors& f, Moves* out) {
  for (int i = 0; i < 3; ++i) {
    out->root[i] = (f.before - 1.0f) * (p_root[i] - p_parent[i]);
    out->mid[i] = (f.along_root - 1.0f) * (p_mid[i] - p_root[i]);
    out->end[i] = (f.along_mid - 1.0f) * (p_end[i] - p_mid[i]);
    out->keep[i] = (f.end_size - 1.0f) * (p_keep[i] - p_end[i]);
  }
}

void ScaleChain(const float p_root[3], const float p_mid[3], const float p_end[3], const Factors& f, Chain* io) {
  float dr[3], dm[3];
  Line(p_root, p_mid, dr);
  Line(p_mid, p_end, dm);
  float sr[3][3], sr_inv[3][3], sm[3][3], sm_inv[3][3], t[3][3], out[3][3];
  ScaleRows(dr, f.along_root, f.across_root, sr);
  ScaleRows(dr, 1.0f / f.along_root, 1.0f / f.across_root, sr_inv);
  ScaleRows(dm, f.along_mid, f.across_mid, sm);
  ScaleRows(dm, 1.0f / f.along_mid, 1.0f / f.across_mid, sm_inv);
  Mul(sr, io->root, out);                       // root' = Sr * root
  std::memcpy(io->root, out, sizeof(out));
  Mul(sm, io->mid, t);                          // middle' = Sm * middle * Sr^-1
  Mul(t, sr_inv, out);
  std::memcpy(io->mid, out, sizeof(out));
  Mul(io->end, sm_inv, t);                      // end' = Se * end * Sm^-1, Se = end_size * I
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) io->end[i][j] = f.end_size * t[i][j];
}

void KeepSize(float end_size, float child[3][3], float move[3]) {
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) child[i][j] /= end_size;
    move[i] /= end_size;
  }
}

}  // namespace dklimbs
