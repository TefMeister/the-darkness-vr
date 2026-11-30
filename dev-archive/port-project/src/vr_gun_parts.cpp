// vr_gun_parts.cpp -- see vr_gun_parts.h (2026-11-30). Pure logic.
#include "vr_gun_parts.h"

#include <cmath>

namespace dkparts {
namespace {
float Dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
float Clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
}  // namespace

const char* ZoneKey(int zone) {
  switch (zone) {
    case kGrip: return "grip";
    case kSlide: return "part";
    case kWell: return "well";
    default: return "none";
  }
}

Out Parts::Step(const In& in, const Settings& s) {
  Out o{};
  o.zone = kNone;
  float spot[kZones][3];
  for (int z = 0; z < kZones; ++z) {
    for (int i = 0; i < 3; ++i)
      spot[z][i] = in.right_pt[i] + s.spot[z][0] * in.right_ax[0][i] + s.spot[z][1] * in.right_ax[1][i] +
                   s.spot[z][2] * in.right_ax[2][i];
    const float dx = in.left_pt[0] - spot[z][0], dy = in.left_pt[1] - spot[z][1], dz = in.left_pt[2] - spot[z][2];
    o.dist[z] = std::sqrt(dx * dx + dy * dy + dz * dz);
  }

  if (!in.grip || !in.gun) {
    zone_ = kNone;
  } else if (zone_ == kNone) {
    int best = kNone;
    for (int z = 0; z < kZones; ++z)
      if ((in.off >> z & 1u) == 0u && o.dist[z] <= s.reach[z] && (best == kNone || o.dist[z] < o.dist[best])) best = z;
    if (best != kNone) {
      zone_ = best;
      closed_ = false;
      back_ = 0.0f;
      armed_ = false;
      seated_once_ = false;
      for (int k = 0; k < 3; ++k)
        for (int j = 0; j < 3; ++j) rel_[k][j] = Dot(in.left_ax[k], in.right_ax[j]);   // rel = L * R^T
    }
  }

  // the left controller in the gun's own axes, from the docked zone's spot
  float local[3] = {0, 0, 0};
  if (zone_ != kNone) {
    const float d[3] = {in.left_pt[0] - spot[zone_][0], in.left_pt[1] - spot[zone_][1], in.left_pt[2] - spot[zone_][2]};
    for (int j = 0; j < 3; ++j) local[j] = Dot(d, in.right_ax[j]);
  }

  // closing and opening the hand on a worked part (never on the front grip)
  const bool works = zone_ == kSlide || zone_ == kWell;
  const bool close_now = works && in.trigger;
  if (close_now && !closed_) {
    for (int j = 0; j < 3; ++j) grab_[j] = local[j];
    seated_once_ = false;
  }
  if (!close_now) {
    if (closed_ && zone_ == kSlide && armed_) o.racked = true;   // let go while pulled back: it springs home
    back_ = 0.0f;
    armed_ = false;
  }
  closed_ = close_now;

  if (closed_ && zone_ == kSlide) {
    back_ = Clamp(local[kBack] - grab_[kBack], 0.0f, s.travel);   // back along the barrel
    if (back_ >= kRackShare * s.travel) armed_ = true;
    if (armed_ && back_ <= kHomeShare * s.travel) {        // pushed home by hand, still closed
      o.racked = true;
      armed_ = false;
    }
  }
  if (closed_ && zone_ == kWell && !seated_once_ && local[kUp] - grab_[kUp] >= s.push) {
    o.seated = true;
    seated_once_ = true;
  }

  o.zone = zone_;
  o.closed = closed_;
  o.slide_back = zone_ == kSlide ? back_ : 0.0f;
  for (int k = 0; k < 3; ++k) {
    float p = zone_ != kNone ? spot[zone_][k] : in.left_pt[k];
    if (zone_ == kSlide) p += back_ * in.right_ax[kBack][k];   // the hand rides the slide back
    o.left_pt[k] = p;
    for (int i = 0; i < 3; ++i)
      o.left_ax[k][i] = zone_ != kNone
                            ? rel_[k][0] * in.right_ax[0][i] + rel_[k][1] * in.right_ax[1][i] + rel_[k][2] * in.right_ax[2][i]
                            : in.left_ax[k][i];
  }
  return o;
}

}  // namespace dkparts
