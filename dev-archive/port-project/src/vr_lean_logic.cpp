// Leaning and ducking, the sums (2026-12-28, DRK-095). See vr_lean_logic.h.
#include "vr_lean_logic.h"

#include <cmath>

#include "vr_body_turn_logic.h"

namespace dklean {

float Limit(float v, float most, float ease) {
  if (most <= 0.0f) return 0.0f;
  if (ease > most) ease = most;
  const float free = most - ease;
  if (v <= free || ease <= 0.0f) return v < most ? v : most;
  return free + ease * (1.0f - std::exp(-(v - free) / ease));
}

Lean Head::Step(const float q[4], const float p[3], float turned_deg, const Settings& s) {
  // the head's forward on the floor plan (x, z): q * (0, 0, -1)
  float f[2] = {-2.0f * (q[0] * q[2] + q[3] * q[1]), -(1.0f - 2.0f * (q[0] * q[0] + q[1] * q[1]))};
  const float l = std::sqrt(f[0] * f[0] + f[1] * f[1]);
  if (l > 1e-4f) { f[0] /= l; f[1] /= l; } else { f[0] = 0.0f; f[1] = -1.0f; }
  if (!have_) {
    neck_[0] = p[0] - s.neck_m * f[0];
    neck_[1] = p[2] - s.neck_m * f[1];
    eye_y_ = p[1];
    have_ = true;
  }
  const float raw[2] = {p[0] - neck_[0], p[2] - neck_[1]};   // the neck he stands on -> the eyes, in the room
  float body[2];
  dkbt::RoomTurn(turned_deg, raw, body);                     // in the body's axes: +x its right, -z its forward
  float right = body[0], fwd = -body[1] - s.neck_m;          // against eyes that look straight along the body
  const float flat = std::sqrt(right * right + fwd * fwd);
  if (flat > 1e-6f) {
    const float k = Limit(flat, s.max_flat, s.ease) / flat;
    right *= k;
    fwd *= k;
  }
  const float dy = p[1] - eye_y_;
  Lean out;
  out.right = right;
  out.fwd = fwd;
  out.up = dy >= 0.0f ? Limit(dy, s.max_up, s.ease) : -Limit(-dy, s.max_down, s.ease);
  return out;
}

}  // namespace dklean
