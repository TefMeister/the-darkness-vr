// The Darkness VR: the app's zone spheres on the port's bones, the rules (2026-12-28, DRK-039). See vr_spheres_logic.h.
#include "vr_spheres_logic.h"

#include <cmath>
#include <cstdio>

#include "vr_json_mini.h"

namespace dkspheres {

namespace {

constexpr float kDegToRad = 0.01745329f;
constexpr float kTiny = 1e-5f;

using dkjson::Num;
using dkjson::Val;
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

// what a sphere of any of the app's three files has in common
void Shape(const Val& z, float len_max, float r_def, float r_max, Zone* h, float r_min = kRMin) {
  h->off = {Num(z, "x", 0.0f), Num(z, "y", 0.0f), Num(z, "z", 0.0f)};
  h->len = Clamp(Num(z, "len", 0.0f), 0.0f, len_max);
  h->r = Clamp(Num(z, "r", r_def), r_min, r_max);
  h->yaw = Num(z, "yaw", 0.0f) * kDegToRad;
  h->pitch = Num(z, "pitch", 0.0f) * kDegToRad;
  if (const Val* nl = z.get("nodes"); nl != nullptr && nl->kind == Val::ARR)
    for (const Val& n : nl->arr) {
      if (n.kind != Val::OBJ || h->nodes >= kNodesMax) continue;
      h->node[h->nodes++] = {fm::V{Num(n, "x", 0.0f), Num(n, "y", 0.0f), Num(n, "z", 0.0f)}, Clamp(Num(n, "r", 0.004f), kRMin, kNodeRMax)};
    }
}
std::string SelJson(const Sel& s) {
  float q[4] = {0, 0, 0, 1};
  if (s.ok) QuatOf(s.frame, q);
  char t[200];
  std::snprintf(t, sizeof(t), "\"sel_ok\":%s,\"sel_at\":[%.4f,%.4f,%.4f],\"sel_q\":[%.5f,%.5f,%.5f,%.5f]", s.ok ? "true" : "false",
                s.at.x, s.at.y, s.at.z, q[0], q[1], q[2], q[3]);
  return t;
}

}  // namespace

bool ParseHandZones(const std::string& text, HandFile* out) {
  Val v;
  if (!dkjson::Parse(text, &v) || v.kind != Val::OBJ) return false;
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
      Shape(z, kLenMax, 0.01f, kRMax, &h);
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
  char t[80];
  std::snprintf(t, sizeof(t), "\"handzones\":{\"n\":%d,\"sel\":%d,", n, sel);
  return t + SelJson(s) + "},";
}

// ---- the gun's own shapes ----

bool ParseGunShapes(const std::string& text, GunFile* out) {
  Val v;
  if (!dkjson::Parse(text, &v) || v.kind != Val::OBJ) return false;
  GunFile f;
  f.sel = static_cast<int>(Num(v, "sel", -1.0f));
  if (const Val* guns = v.get("guns"); guns != nullptr && guns->kind == Val::OBJ)
    for (const auto& [name, list] : guns->obj) {
      if (list.kind != Val::ARR) continue;
      std::vector<GunShape>& l = f.guns[name];
      for (const Val& z : list.arr) {
        if (z.kind != Val::OBJ || static_cast<int>(l.size()) >= kGunShapesMax) continue;
        GunShape s;
        if (const Val* on = z.get("on"); on != nullptr && on->kind == Val::STR) s.on = on->s;
        Shape(z, kGunLenMax, 0.01f, kGunRMax, &s.z);
        l.push_back(std::move(s));
      }
    }
  *out = std::move(f);
  return true;
}

Frame GunFrame(const GunPlace& g, const float at[3], const float part_ax[3][3], float units_per_metre) {
  // a direction of the gun's own space in the world: through the hand's axes
  auto world = [&](const float v[3]) {
    fm::V w{0, 0, 0};
    for (int k = 0; k < 3; ++k) {
      const float h = g.rot[k][0] * v[0] + g.rot[k][1] * v[1] + g.rot[k][2] * v[2];
      w = w + fm::V{g.ax[k][0], g.ax[k][1], g.ax[k][2]} * h;
    }
    return w;
  };
  fm::V org{g.pt[0], g.pt[1], g.pt[2]};
  for (int k = 0; k < 3; ++k) org = org + fm::V{g.ax[k][0], g.ax[k][1], g.ax[k][2]} * g.t[k];
  Frame f;
  f.o = (org + world(at) * g.size) * (1.0f / units_per_metre);
  f.z = Unit(world(part_ax[0]), fm::V{1, 0, 0});            // the barrel's line
  const fm::V up = world(part_ax[2]);
  f.y = Unit(up - f.z * fm::dot(up, f.z), std::fabs(f.z.z) < 0.9f ? fm::V{0, 0, 1} : fm::V{0, 1, 0});
  f.x = fm::cross(f.y, f.z);
  return f;
}

int PlaceGunShape(const GunShape& s, const Frame& f, float size, fm::Tube* out, int room) {
  if (room <= 0) return 0;
  const Signs own;
  const Zone& z = s.z;
  const fm::V c = f.o + InFrame(f, z.off * size, own);
  const float cy = std::cos(z.yaw), sy = std::sin(z.yaw), cp = std::cos(z.pitch), sp = std::sin(z.pitch);
  const fm::V half = InFrame(f, fm::V{sy * cp, sp, cy * cp}, own) * (z.len * size * 0.5f);
  int n = 0;
  out[n++] = {c - half, c + half, z.r * size};
  for (int k = 0; k < z.nodes && n < room; ++k) {
    const fm::V at = c + InFrame(f, z.node[k].off * size, own);
    out[n++] = {at, at, z.node[k].r * size};
  }
  return n;
}

std::string GunShapesJson(const std::string& gun, const std::string& joints, int n, int sel, const Sel& s, const fm::Gaps* gaps) {
  char t[120];
  std::snprintf(t, sizeof(t), "\",\"n\":%d,\"sel\":%d,", n, sel);
  std::string o = "\"gunshapes\":{\"gun\":\"" + gun + "\",\"joints\":\"" + joints + t + SelJson(s);
  if (gaps != nullptr)
    for (int h = 0; h < 2; ++h) {
      const char side = h == 0 ? 'l' : 'r';
      std::snprintf(t, sizeof(t), ",\"%c_mm\":[", side);
      o += t;
      for (int f = 0; f < fm::FINGERS; ++f) {
        std::snprintf(t, sizeof(t), f ? ",%.1f" : "%.1f", (gaps[h].with[f] < 0 ? 0.999f : gaps[h].gap[f]) * 1000.0f);
        o += t;
      }
      std::snprintf(t, sizeof(t), "],\"%c_with\":[%d,%d,%d,%d,%d]", side, gaps[h].with[0], gaps[h].with[1], gaps[h].with[2], gaps[h].with[3], gaps[h].with[4]);
      o += t;
    }
  return o + "},";
}

// ---- the body and the world ----

int JointOf(const std::string& name) {
  static const char* const kNames[kBodyJoints] = {"Head",       "Neck_0",     "Spine_2", "Spine_0", "Hip",    "L_Shoulder", "R_Shoulder", "L_UpperArm",
                                                  "R_UpperArm", "L_Thigh",    "R_Thigh", "L_Shin",  "R_Shin", "L_Foot",     "R_Foot"};
  for (int i = 0; i < kBodyJoints; ++i)
    if (name == kNames[i]) return i;
  return -1;
}

std::string Solid::Key() const {
  char t[60];
  std::snprintf(t, sizeof(t), "%.4f %.4f %.4f", made.x, made.y, made.z);
  return t;
}

bool ParseSolids(const std::string& text, SolidFile* out) {
  Val v;
  if (!dkjson::Parse(text, &v) || v.kind != Val::OBJ) return false;
  SolidFile f;
  f.sel = static_cast<int>(Num(v, "sel", -1.0f));
  if (const Val* list = v.get("spheres"); list != nullptr && list->kind == Val::ARR)
    for (const Val& z : list->arr) {
      if (z.kind != Val::OBJ || static_cast<int>(f.shapes.size()) >= kSolidShapes) continue;
      Solid s;
      if (const Val* on = z.get("on"); on != nullptr && on->kind == Val::STR) {
        s.world = on->s == "world";
        s.joint = s.world ? -1 : JointOf(on->s);
      }
      s.made = {Num(z, "wx", 0.0f), Num(z, "wy", 0.0f), Num(z, "wz", 0.0f)};
      Shape(z, kSolidLenMax, 0.03f, kSolidRMax, &s.z, kSolidRMin);
      f.shapes.push_back(std::move(s));
    }
  *out = std::move(f);
  return true;
}

int PlaceSolid(const Zone& z, const Frame& f, fm::Tube* out, int room) {
  GunShape s;
  s.z = z;
  return PlaceGunShape(s, f, 1.0f, out, room);
}

fm::V PushOut(const fm::Tube* tube, int n, fm::V centre, float r, float* deep) {
  fm::V best{0, 0, 0};
  *deep = 0.0f;
  for (int i = 0; i < n; ++i) {
    const fm::Tube& t = tube[i];
    const fm::V d = t.b - t.a;
    const float l2 = fm::dot(d, d);
    const float k = l2 > 1e-10f ? Clamp(fm::dot(centre - t.a, d) / l2, 0.0f, 1.0f) : 0.0f;
    const fm::V out = centre - (t.a + d * k);
    const float dist = fm::len(out), depth = r + t.r - dist;
    if (depth > *deep && dist > kTiny) {
      *deep = depth;
      best = out * (depth / dist);
    }
  }
  return best;
}

fm::V RoomToWorld(const float rows[16], const float head_p[3], const float head_q[4], float units_per_metre, const float room[3]) {
  float m[3][3], dh[3];
  QuatToRot(head_q, m);
  const float d[3] = {room[0] - head_p[0], room[1] - head_p[1], room[2] - head_p[2]};
  for (int j = 0; j < 3; ++j) dh[j] = m[0][j] * d[0] + m[1][j] * d[1] + m[2][j] * d[2];
  return Row(rows, 3) * (1.0f / units_per_metre) + Row(rows, 0) * dh[0] - Row(rows, 1) * dh[1] - Row(rows, 2) * dh[2];
}

Frame RoomFrame(const float rows[16], const float head_q[4], fm::V at_world) {
  const float none[3] = {0, 0, 0}, right[3] = {1, 0, 0}, up[3] = {0, 1, 0}, front[3] = {0, 0, -1};   // OpenXR: -z is ahead
  float bare[16] = {};                                                                                // the rows without their place
  for (int i = 0; i < 12; ++i) bare[i] = rows[i];
  Frame f;
  f.o = at_world;
  f.x = Unit(RoomToWorld(bare, none, head_q, 1.0f, right), fm::V{1, 0, 0});
  f.y = Unit(RoomToWorld(bare, none, head_q, 1.0f, up), fm::V{0, 0, 1});
  f.z = Unit(RoomToWorld(bare, none, head_q, 1.0f, front), fm::V{0, 1, 0});
  return f;
}

std::string WriteKept(const std::vector<Kept>& all) {
  std::string o;
  for (const Kept& k : all) {
    o += k.level + "\t" + k.key + "\t";
    const fm::V v[4] = {k.f.o, k.f.x, k.f.y, k.f.z};
    char t[80];
    for (int i = 0; i < 4; ++i) {
      std::snprintf(t, sizeof(t), i < 3 ? "%.5f %.5f %.5f " : "%.5f %.5f %.5f\n", v[i].x, v[i].y, v[i].z);
      o += t;
    }
  }
  return o;
}

std::vector<Kept> ReadKept(const std::string& text) {
  std::vector<Kept> all;
  for (size_t at = 0; at < text.size();) {
    size_t end = text.find('\n', at);
    if (end == std::string::npos) end = text.size();
    const std::string line = text.substr(at, end - at);
    at = end + 1;
    const size_t a = line.find('\t'), b = a == std::string::npos ? a : line.find('\t', a + 1);
    if (b == std::string::npos) continue;
    Kept k;
    k.level = line.substr(0, a);
    k.key = line.substr(a + 1, b - a - 1);
    fm::V* v[4] = {&k.f.o, &k.f.x, &k.f.y, &k.f.z};
    float n[12];
    if (std::sscanf(line.c_str() + b + 1, "%f %f %f %f %f %f %f %f %f %f %f %f", n, n + 1, n + 2, n + 3, n + 4, n + 5, n + 6, n + 7, n + 8, n + 9, n + 10, n + 11) != 12) continue;
    for (int i = 0; i < 4; ++i) *v[i] = {n[3 * i], n[3 * i + 1], n[3 * i + 2]};
    all.push_back(std::move(k));
  }
  return all;
}

std::string SolidsJson(int n, int shapes, int world_near, int sel, const Sel& s, const float push_mm[2]) {
  char t[300];
  std::snprintf(t, sizeof(t), "\"solids\":{\"n\":%d,\"shapes\":%d,\"world_near\":%d,\"sel\":%d,\"sel_ok\":%s,\"sel_at\":[%.4f,%.4f,%.4f],\"push_mm\":[%.1f,%.1f]},",
                n, shapes, world_near, sel, s.ok ? "true" : "false", s.at.x, s.at.y, s.at.z, push_mm[0], push_mm[1]);
  return t;
}

}  // namespace dkspheres
