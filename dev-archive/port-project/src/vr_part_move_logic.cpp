// See vr_part_move_logic.h.
#include "vr_part_move_logic.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace dkmove {
namespace {

constexpr float kPi = 3.14159265358979f;

// ---- a small reader for the app's JSON (objects, arrays, strings, numbers; no escapes inside the keys it looks for) ----
size_t Blank(const std::string& s, size_t i) {
  while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) ++i;
  return i;
}

// the index just past the string that opens at i (s[i] == '"'); npos = it never closes
size_t PastString(const std::string& s, size_t i) {
  for (++i; i < s.size(); ++i) {
    if (s[i] == '\\') { ++i; continue; }
    if (s[i] == '"') return i + 1;
  }
  return std::string::npos;
}

// the index just past the value that starts at i; npos = broken text
size_t PastValue(const std::string& s, size_t i) {
  i = Blank(s, i);
  if (i >= s.size()) return std::string::npos;
  if (s[i] == '"') return PastString(s, i);
  if (s[i] == '{' || s[i] == '[') {
    int depth = 0;
    for (; i < s.size(); ++i) {
      if (s[i] == '"') {
        i = PastString(s, i);
        if (i == std::string::npos) return i;
        --i;
        continue;
      }
      if (s[i] == '{' || s[i] == '[') ++depth;
      if (s[i] == '}' || s[i] == ']')
        if (--depth == 0) return i + 1;
    }
    return std::string::npos;
  }
  while (i < s.size() && s[i] != ',' && s[i] != '}' && s[i] != ']' && s[i] != ' ' && s[i] != '\t' && s[i] != '\r' && s[i] != '\n') ++i;
  return i;
}

// the value of `key` in the object that opens at obj (s[obj] == '{'): where it starts; npos = not there
size_t Member(const std::string& s, size_t obj, const std::string& key) {
  if (obj == std::string::npos) return obj;
  obj = Blank(s, obj);
  if (obj >= s.size() || s[obj] != '{') return std::string::npos;
  size_t i = Blank(s, obj + 1);
  while (i < s.size() && s[i] == '"') {
    const size_t name_end = PastString(s, i);
    if (name_end == std::string::npos) return name_end;
    const bool hit = s.compare(i + 1, name_end - i - 2, key) == 0 && name_end - i - 2 == key.size();
    size_t v = Blank(s, name_end);
    if (v >= s.size() || s[v] != ':') return std::string::npos;
    v = Blank(s, v + 1);
    if (hit) return v;
    i = PastValue(s, v);
    if (i == std::string::npos) return i;
    i = Blank(s, i);
    if (i < s.size() && s[i] == ',') i = Blank(s, i + 1);
  }
  return std::string::npos;
}

bool Number(const std::string& s, size_t at, float* out) {
  if (at == std::string::npos) return false;
  at = Blank(s, at);
  if (at >= s.size()) return false;
  const char* a = s.c_str() + at;
  char* end = nullptr;
  const double v = std::strtod(a, &end);
  if (end == a || !std::isfinite(v)) return false;
  *out = static_cast<float>(v);
  return true;
}

// [a, b, c] at `at` -> three numbers
bool Three(const std::string& s, size_t at, float out[3]) {
  if (at == std::string::npos) return false;
  at = Blank(s, at);
  if (at >= s.size() || s[at] != '[') return false;
  size_t i = at + 1;
  for (int k = 0; k < 3; ++k) {
    if (!Number(s, i, &out[k])) return false;
    i = Blank(s, PastValue(s, i));
    if (i >= s.size()) return false;
    if (k < 2) {
      if (s[i] != ',') return false;
      ++i;
    }
  }
  return true;
}

void Mul(const float a[4], const float b[4], float out[4]) {
  const float x = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
  const float y = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
  const float z = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
  const float w = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
  out[0] = x; out[1] = y; out[2] = z; out[3] = w;
}

void Unit(float q[4]) {
  const float n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
  if (n < 1e-6f) { q[0] = q[1] = q[2] = 0.0f; q[3] = 1.0f; return; }
  for (int i = 0; i < 4; ++i) q[i] /= n;
}

// q * v (x y z w)
void Rotate(const float q[4], const float v[3], float out[3]) {
  const float x = q[0], y = q[1], z = q[2], w = q[3];
  const float tx = 2.0f * (y * v[2] - z * v[1]), ty = 2.0f * (z * v[0] - x * v[2]), tz = 2.0f * (x * v[1] - y * v[0]);
  out[0] = v[0] + w * tx + (y * tz - z * ty);
  out[1] = v[1] + w * ty + (z * tx - x * tz);
  out[2] = v[2] + w * tz + (x * ty - y * tx);
}

}  // namespace

bool Read(const std::string& text, const std::string& gun, const std::string& move, Track* out) {
  *out = Track{};
  const size_t m = Member(text, Member(text, Blank(text, 0), gun), move);
  if (m == std::string::npos || m >= text.size() || text[m] != '{') return false;
  float steps = static_cast<float>(kDefaultSteps);
  if (Number(text, Member(text, m, "steps"), &steps)) out->steps = std::clamp(static_cast<int>(std::lround(steps)), 1, kMaxSteps);
  const size_t keys = Member(text, m, "keys");
  if (keys != std::string::npos && keys < text.size() && text[keys] == '[') {
    size_t i = Blank(text, keys + 1);
    while (i < text.size() && text[i] == '{' && out->n < kMaxKeys) {
      Key k{};
      const bool good = Number(text, Member(text, i, "at"), &k.at) && Three(text, Member(text, i, "pos"), k.pos) &&
                        k.at >= 0.0f && k.at <= static_cast<float>(out->steps);
      if (!Three(text, Member(text, i, "rot"), k.rot)) k.rot[0] = k.rot[1] = k.rot[2] = 0.0f;
      if (good) out->keys[out->n++] = k;
      i = PastValue(text, i);
      if (i == std::string::npos) break;
      i = Blank(text, i);
      if (i < text.size() && text[i] == ',') i = Blank(text, i + 1);
    }
    std::sort(out->keys, out->keys + out->n, [](const Key& a, const Key& b) { return a.at < b.at; });
  } else {
    Key a{}, b{};
    if (Three(text, Member(text, m, "start"), a.pos) && Three(text, Member(text, m, "end"), b.pos)) {
      b.at = static_cast<float>(out->steps);
      out->keys[0] = a;
      out->keys[1] = b;
      out->n = 2;
    }
  }
  out->ok = out->n >= 2;
  if (!out->ok) out->n = 0;
  return out->ok;
}

void EulerDeg(float x_deg, float y_deg, float z_deg, float q[4]) {
  auto axis = [](int i, float deg, float o[4]) {
    const float h = deg * kPi / 360.0f, s = std::sin(h);
    o[0] = i == 0 ? s : 0.0f; o[1] = i == 1 ? s : 0.0f; o[2] = i == 2 ? s : 0.0f; o[3] = std::cos(h);
  };
  float qx[4], qy[4], qz[4], yx[4];
  axis(0, x_deg, qx); axis(1, y_deg, qy); axis(2, z_deg, qz);
  Mul(qy, qx, yx);
  Mul(yx, qz, q);
}

void At(const Track& t, float step, float pos_m[3], float q[4]) {
  pos_m[0] = pos_m[1] = pos_m[2] = 0.0f;
  q[0] = q[1] = q[2] = 0.0f; q[3] = 1.0f;
  if (!t.ok || t.n < 2) return;
  auto whole = [&](const Key& k) {
    for (int i = 0; i < 3; ++i) pos_m[i] = k.pos[i];
    EulerDeg(k.rot[0], k.rot[1], k.rot[2], q);
  };
  if (step <= t.keys[0].at) { whole(t.keys[0]); return; }
  for (int i = 1; i < t.n; ++i) {
    const Key& a = t.keys[i - 1];
    const Key& b = t.keys[i];
    if (step > b.at) continue;
    const float span = b.at - a.at, k = span > 1e-6f ? (step - a.at) / span : 1.0f;
    float qa[4], qb[4];
    EulerDeg(a.rot[0], a.rot[1], a.rot[2], qa);
    EulerDeg(b.rot[0], b.rot[1], b.rot[2], qb);
    if (qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3] < 0.0f)
      for (int j = 0; j < 4; ++j) qb[j] = -qb[j];
    for (int j = 0; j < 3; ++j) pos_m[j] = a.pos[j] + (b.pos[j] - a.pos[j]) * k;
    for (int j = 0; j < 4; ++j) q[j] = qa[j] + (qb[j] - qa[j]) * k;
    Unit(q);
    return;
  }
  whole(t.keys[t.n - 1]);
}

void ToRows(const float pos_m[3], float units_per_metre, float rows[3]) {
  rows[0] = -pos_m[0] * units_per_metre;   // right = minus the gun's left
  rows[1] = -pos_m[2] * units_per_metre;   // back = minus forward
  rows[2] = pos_m[1] * units_per_metre;    // up
}

void TurnRows(const float q[4], const float right_ax[3][3], const float in[3][3], float out[3][3]) {
  // the gun's own lines in the world: left, up, forward
  float gx[3], gy[3], gz[3];
  for (int i = 0; i < 3; ++i) {
    gx[i] = -right_ax[0][i];
    gy[i] = right_ax[2][i];
    gz[i] = -right_ax[1][i];
  }
  for (int r = 0; r < 3; ++r) {
    const float c[3] = {in[r][0] * gx[0] + in[r][1] * gx[1] + in[r][2] * gx[2],
                        in[r][0] * gy[0] + in[r][1] * gy[1] + in[r][2] * gy[2],
                        in[r][0] * gz[0] + in[r][1] * gz[1] + in[r][2] * gz[2]};
    float t[3];
    Rotate(q, c, t);
    for (int i = 0; i < 3; ++i) out[r][i] = t[0] * gx[i] + t[1] * gy[i] + t[2] * gz[i];
  }
}

}  // namespace dkmove
