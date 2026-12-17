// The Darkness VR: a touched head's colour, look and hiss (DRK-044, DRK-045). See vr_heads_react_logic.h.
#include "vr_heads_react_logic.h"

#include <cmath>

namespace dkreact {

namespace {
constexpr float kDtMax = 0.1f;    // a longer gap between steps (a loading pause) counts as this
constexpr float kRad = 3.14159265f / 180.0f;
float Toward(float v, float want, float seconds, float dt) {   // v moved to want, a full 0 .. 1 swing taking `seconds`
  const float step = seconds > 1e-4f ? dt / seconds : 1.0f;
  return v < want ? std::fmin(want, v + step) : std::fmax(want, v - step);
}
}  // namespace

Out Step(const In& in, const Settings& s, State* st) {
  Out o{};
  const float dt = in.dt < 0.0f ? 0.0f : (in.dt > kDtMax ? kDtMax : in.dt);
  if (st->rest_left > 0.0f) st->rest_left -= dt;
  if (st->look_left > 0.0f) st->look_left -= dt;
  const bool began = in.touching && !st->was_touching;
  st->touch_age = began || !in.touching ? 0.0f : st->touch_age + dt;
  st->was_touching = in.touching;
  if (s.on < 1) {
    st->tint = st->tint_want = st->look = st->look_left = 0.0f;
    return o;
  }
  const bool hard = s.on >= 2 && in.touching && in.closing >= s.hard_speed && st->rest_left <= 0.0f &&
                    st->touch_age <= s.hit_window;
  if (hard) {
    o.hit = true;
    o.speed = in.closing;
    st->rest_left = s.rest;
    st->look_left = s.look_s;
    st->tint_want = s.hit_tint;
  } else if (began) {
    o.touch = true;
    o.speed = in.closing;
    if (st->tint_want < s.touch_tint) st->tint_want = s.touch_tint;
  }
  if (in.touching || st->look_left > 0.0f) {
    st->tint = Toward(st->tint, st->tint_want, s.tint_in * (st->tint_want > 0.0f ? 1.0f / st->tint_want : 1.0f), dt);
  } else {   // the hand gone and the look over: the colour fades, and the next touch starts from a touch's strength
    st->tint = Toward(st->tint, 0.0f, s.tint_out, dt);
    st->tint_want = 0.0f;
  }
  st->look = st->look_left > 0.0f ? Toward(st->look, 1.0f, s.look_in, dt) : Toward(st->look, 0.0f, s.look_out, dt);
  o.tint = st->tint;
  o.look = st->look * st->look * (3.0f - 2.0f * st->look);   // eased at both ends
  return o;
}

void Turn(const float from[3], const float to[3], float amount, float max_deg, float r[3][3]) {
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) r[i][j] = i == j ? 1.0f : 0.0f;
  const float lf = std::sqrt(from[0] * from[0] + from[1] * from[1] + from[2] * from[2]);
  const float lt = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
  if (lf < 1e-5f || lt < 1e-5f || amount <= 0.0f) return;
  const float a[3] = {from[0] / lf, from[1] / lf, from[2] / lf}, b[3] = {to[0] / lt, to[1] / lt, to[2] / lt};
  float u[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
  float ul = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
  float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  d = d > 1.0f ? 1.0f : d < -1.0f ? -1.0f : d;
  if (ul < 1e-5f) {
    if (d > 0.0f) return;                        // already in line
    const float alt[3] = {std::fabs(a[0]) < 0.9f ? 1.0f : 0.0f, std::fabs(a[0]) < 0.9f ? 0.0f : 1.0f, 0.0f};   // opposite: any line across
    u[0] = a[1] * alt[2] - a[2] * alt[1]; u[1] = a[2] * alt[0] - a[0] * alt[2]; u[2] = a[0] * alt[1] - a[1] * alt[0];
    ul = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
  }
  for (float& v : u) v /= ul;
  float angle = std::acos(d);
  if (angle > max_deg * kRad) angle = max_deg * kRad;
  angle *= amount > 1.0f ? 1.0f : amount;
  const float c = std::cos(angle), sn = std::sin(angle), t = 1.0f - c;
  r[0][0] = c + u[0] * u[0] * t;        r[0][1] = u[0] * u[1] * t - u[2] * sn; r[0][2] = u[0] * u[2] * t + u[1] * sn;
  r[1][0] = u[1] * u[0] * t + u[2] * sn; r[1][1] = c + u[1] * u[1] * t;        r[1][2] = u[1] * u[2] * t - u[0] * sn;
  r[2][0] = u[2] * u[0] * t - u[1] * sn; r[2][1] = u[2] * u[1] * t + u[0] * sn; r[2][2] = c + u[2] * u[2] * t;
}

}  // namespace dkreact
