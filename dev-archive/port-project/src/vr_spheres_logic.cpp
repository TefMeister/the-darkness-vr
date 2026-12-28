// The Darkness VR: the app's zone spheres on the port's bones, the rules (2026-12-28, DRK-039). See vr_spheres_logic.h.
#include "vr_spheres_logic.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

namespace dkspheres {

namespace {

constexpr float kDegToRad = 0.01745329f;
constexpr float kTiny = 1e-5f;

// ---- a small reader for the app's files: objects, lists, numbers, strings, true / false / null ----
struct Val {
  enum Kind { NONE, NUM, STR, BOOL, ARR, OBJ } kind = NONE;
  double n = 0.0;
  bool b = false;
  std::string s;
  std::vector<Val> arr;
  std::map<std::string, Val> obj;
  const Val* get(const char* key) const {
    if (kind != OBJ) return nullptr;
    const auto it = obj.find(key);
    return it == obj.end() ? nullptr : &it->second;
  }
};
constexpr int kDepthMax = 12;
void Blank(const std::string& t, size_t* i) {
  while (*i < t.size() && (t[*i] == ' ' || t[*i] == '\t' || t[*i] == '\r' || t[*i] == '\n')) ++*i;
}
bool Str(const std::string& t, size_t* i, std::string* out) {
  if (*i >= t.size() || t[*i] != '"') return false;
  for (++*i; *i < t.size(); ++*i) {
    if (t[*i] == '"') { ++*i; return true; }
    if (t[*i] == '\\' && *i + 1 < t.size()) ++*i;
    out->push_back(t[*i]);
  }
  return false;
}
bool Value(const std::string& t, size_t* i, Val* v, int depth) {
  Blank(t, i);
  if (*i >= t.size() || depth > kDepthMax) return false;
  const char c = t[*i];
  if (c == '{') {
    v->kind = Val::OBJ;
    ++*i;
    Blank(t, i);
    if (*i < t.size() && t[*i] == '}') { ++*i; return true; }
    for (;;) {
      Blank(t, i);
      std::string key;
      if (!Str(t, i, &key)) return false;
      Blank(t, i);
      if (*i >= t.size() || t[*i] != ':') return false;
      ++*i;
      if (!Value(t, i, &v->obj[key], depth + 1)) return false;
      Blank(t, i);
      if (*i >= t.size()) return false;
      if (t[*i] == ',') { ++*i; continue; }
      if (t[*i] == '}') { ++*i; return true; }
      return false;
    }
  }
  if (c == '[') {
    v->kind = Val::ARR;
    ++*i;
    Blank(t, i);
    if (*i < t.size() && t[*i] == ']') { ++*i; return true; }
    for (;;) {
      v->arr.emplace_back();
      if (!Value(t, i, &v->arr.back(), depth + 1)) return false;
      Blank(t, i);
      if (*i >= t.size()) return false;
      if (t[*i] == ',') { ++*i; continue; }
      if (t[*i] == ']') { ++*i; return true; }
      return false;
    }
  }
  if (c == '"') { v->kind = Val::STR; return Str(t, i, &v->s); }
  if (t.compare(*i, 4, "true") == 0) { v->kind = Val::BOOL; v->b = true; *i += 4; return true; }
  if (t.compare(*i, 5, "false") == 0) { v->kind = Val::BOOL; v->b = false; *i += 5; return true; }
  if (t.compare(*i, 4, "null") == 0) { *i += 4; return true; }
  char* end = nullptr;
  const double d = std::strtod(t.c_str() + *i, &end);
  if (end == t.c_str() + *i) return false;
  v->kind = Val::NUM;
  v->n = d;
  *i = static_cast<size_t>(end - t.c_str());
  return true;
}
float Num(const Val& o, const char* key, float fallback) {
  const Val* x = o.get(key);
  return x != nullptr && x->kind == Val::NUM && std::isfinite(x->n) ? static_cast<float>(x->n) : fallback;
}
float Clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

fm::V Unit(fm::V v, fm::V fallback) {
  const float l = fm::len(v);
  return l > kTiny ? v * (1.0f / l) : fallback;
}
void QuatToRot(const float q[4], float m[3][3]) {   // vr_hand_ik.cpp's, the same sums
  const float x = q[0], y = q[1], z = q[2], w = q[3];
  m[0][0] = 1 - 2 * (y * y + z * z); m[0][1] = 2 * (x * y - z * w);     m[0][2] = 2 * (x * z + y * w);
  m[1][0] = 2 * (x * y + z * w);     m[1][1] = 1 - 2 * (x * x + z * z); m[1][2] = 2 * (y * z - x * w);
  m[2][0] = 2 * (x * z - y * w);     m[2][1] = 2 * (y * z + x * w);     m[2][2] = 1 - 2 * (x * x + y * y);
}
fm::V Row(const float rows[16], int r) { return {rows[4 * r], rows[4 * r + 1], rows[4 * r + 2]}; }
fm::V InFrame(const Frame& f, fm::V off, const Signs& s) {
  return f.x * (off.x * s.x) + f.y * (off.y * s.y) + f.z * (off.z * s.z);
}

}  // namespace

bool ParseHandZones(const std::string& text, HandFile* out) {
  Val v;
  size_t i = 0;
  if (!Value(text, &i, &v, 0) || v.kind != Val::OBJ) return false;
  HandFile f;
  f.sel = static_cast<int>(Num(v, "sel", -1.0f));
  f.node_sel = static_cast<int>(Num(v, "node", -1.0f));
  const Val* show = v.get("show");
  f.show = show != nullptr && show->kind == Val::BOOL && show->b;
  if (const Val* list = v.get("zones"); list != nullptr && list->kind == Val::ARR)
    for (const Val& z : list->arr) {
      if (z.kind != Val::OBJ) continue;   // Village's rule: skipped, and it does not count for "sel"
      Zone h;
      const Val* arm = z.get("arm");
      h.side = arm != nullptr && arm->kind == Val::STR && (arm->s == "R" || arm->s == "r") ? 1 : 0;
      h.shape = static_cast<int>(Num(z, "shape", 0.0f));
      if (h.shape < 0 || h.shape >= fm::SHAPES) h.shape = 0;
      h.off = {Num(z, "x", 0.0f), Num(z, "y", 0.0f), Num(z, "z", 0.0f)};
      h.len = Clamp(Num(z, "len", 0.0f), 0.0f, kLenMax);
      h.r = Clamp(Num(z, "r", 0.01f), kRMin, kRMax);
      h.yaw = Num(z, "yaw", 0.0f) * kDegToRad;
      h.pitch = Num(z, "pitch", 0.0f) * kDegToRad;
      if (const Val* nl = z.get("nodes"); nl != nullptr && nl->kind == Val::ARR)
        for (const Val& n : nl->arr) {
          if (n.kind != Val::OBJ || h.nodes >= kNodesMax) continue;
          h.node[h.nodes++] = {fm::V{Num(n, "x", 0.0f), Num(n, "y", 0.0f), Num(n, "z", 0.0f)}, Clamp(Num(n, "r", 0.004f), kRMin, kNodeRMax)};
        }
      f.zones.push_back(h);
    }
  *out = std::move(f);
  return true;
}

Frame FrameOfShape(const fm::Arm& arm, const fm::V axis[fm::FINGERS], int shape) {
  if (shape < 0 || shape >= fm::SHAPES) shape = 0;
  const fm::Tube& t = arm.shape[shape];
  Frame f;
  f.o = t.a;
  f.x = Unit(t.b - t.a, fm::V{1, 0, 0});
  // the palm and the forearm take the index finger's bending line (the palm ends on its knuckle)
  const fm::V bend = axis[shape < fm::PALM ? shape / fm::BONES : 0];
  fm::V z = bend - f.x * fm::dot(bend, f.x);
  if (fm::len(z) <= kTiny) {   // the bending line along the bone (never in a real hand): any line square to the bone
    const fm::V other = std::fabs(f.x.x) < 0.9f ? fm::V{1, 0, 0} : fm::V{0, 1, 0};
    z = other - f.x * fm::dot(other, f.x);
  }
  f.z = Unit(z, fm::V{0, 0, 1});
  f.y = fm::cross(f.z, f.x);
  return f;
}

int PlaceZone(const Zone& z, const Frame& f, const Signs& s, fm::Tube* out, int room) {
  if (room <= 0) return 0;
  const fm::V c = f.o + InFrame(f, z.off, s);
  fm::V dir = f.x;
  if (z.yaw != 0.0f || z.pitch != 0.0f) {   // tilt about z (up / down), then turn about y (sideways; Village's sign)
    const float cp = std::cos(z.pitch), sp = std::sin(z.pitch), cy = std::cos(z.yaw), sy = std::sin(z.yaw);
    dir = InFrame(f, fm::V{cp * cy, sp, -cp * sy}, s);
  }
  int n = 0;
  out[n++] = {c - dir * (z.len * 0.5f), c + dir * (z.len * 0.5f), z.r};
  for (int k = 0; k < z.nodes && n < room; ++k) {
    const fm::V at = c + InFrame(f, z.node[k].off, s);
    out[n++] = {at, at, z.node[k].r};
  }
  return n;
}

void QuatOf(const Frame& f, float q[4]) {
  // the rotation whose columns are x, y, z (Shepperd's way, the largest of the four first)
  const float m00 = f.x.x, m10 = f.x.y, m20 = f.x.z, m01 = f.y.x, m11 = f.y.y, m21 = f.y.z, m02 = f.z.x, m12 = f.z.y, m22 = f.z.z;
  const float tr = m00 + m11 + m22;
  if (tr > 0.0f) {
    const float k = std::sqrt(tr + 1.0f) * 2.0f;
    q[3] = 0.25f * k; q[0] = (m21 - m12) / k; q[1] = (m02 - m20) / k; q[2] = (m10 - m01) / k;
  } else if (m00 > m11 && m00 > m22) {
    const float k = std::sqrt(1.0f + m00 - m11 - m22) * 2.0f;
    q[3] = (m21 - m12) / k; q[0] = 0.25f * k; q[1] = (m01 + m10) / k; q[2] = (m02 + m20) / k;
  } else if (m11 > m22) {
    const float k = std::sqrt(1.0f + m11 - m00 - m22) * 2.0f;
    q[3] = (m02 - m20) / k; q[0] = (m01 + m10) / k; q[1] = 0.25f * k; q[2] = (m12 + m21) / k;
  } else {
    const float k = std::sqrt(1.0f + m22 - m00 - m11) * 2.0f;
    q[3] = (m10 - m01) / k; q[0] = (m02 + m20) / k; q[1] = (m12 + m21) / k; q[2] = 0.25f * k;
  }
}

int PlaceHand(const HandFile& file, int side, const fm::Arm& arm, const fm::V axis[fm::FINGERS], const Signs& s,
              fm::Tube* out, int* src, int room, Sel* sel) {
  int n = 0;
  for (int i = 0; i < static_cast<int>(file.zones.size()) && n < room; ++i) {
    const Zone& z = file.zones[i];
    if (z.side != side) continue;
    const Frame f = FrameOfShape(arm, axis, z.shape);
    const int made = PlaceZone(z, f, s, out + n, room - n);
    for (int k = 0; k < made; ++k) src[n + k] = i;
    if (i == file.sel && made > 0 && sel != nullptr) {
      sel->ok = true;
      sel->at = (out[n].a + out[n].b) * 0.5f;
      sel->frame = f;
    }
    n += made;
  }
  return n;
}

fm::V DirToRoom(const float rows[16], const float head_q[4], fm::V world) {
  // vr_hand_ik.cpp lays a head-relative vector dh along the rows as  dh.x * right - dh.y * down - dh.z * forward
  const float dh[3] = {fm::dot(world, Row(rows, 0)), -fm::dot(world, Row(rows, 1)), -fm::dot(world, Row(rows, 2))};
  float m[3][3];
  QuatToRot(head_q, m);
  // there: dh[j] = sum_i m[i][j] * d[i]  (d into the head's axes), so here d = m * dh
  return {m[0][0] * dh[0] + m[0][1] * dh[1] + m[0][2] * dh[2], m[1][0] * dh[0] + m[1][1] * dh[1] + m[1][2] * dh[2],
          m[2][0] * dh[0] + m[2][1] * dh[1] + m[2][2] * dh[2]};
}

void WorldToRoom(const float rows[16], const float head_p[3], const float head_q[4], float units_per_metre,
                 fm::V world_m, float out[3]) {
  const fm::V rel = world_m - Row(rows, 3) * (1.0f / units_per_metre);   // from the camera, metres
  const fm::V d = DirToRoom(rows, head_q, rel);
  out[0] = head_p[0] + d.x;
  out[1] = head_p[1] + d.y;
  out[2] = head_p[2] + d.z;
}

std::string HandZonesJson(int n, int sel, const Sel& s) {
  float q[4] = {0, 0, 0, 1};
  if (s.ok) QuatOf(s.frame, q);
  char t[260];
  std::snprintf(t, sizeof(t), "\"handzones\":{\"n\":%d,\"sel\":%d,\"sel_ok\":%s,\"sel_at\":[%.4f,%.4f,%.4f],\"sel_q\":[%.5f,%.5f,%.5f,%.5f]},",
                n, sel, s.ok ? "true" : "false", s.at.x, s.at.y, s.at.z, q[0], q[1], q[2], q[3]);
  return t;
}

}  // namespace dkspheres
