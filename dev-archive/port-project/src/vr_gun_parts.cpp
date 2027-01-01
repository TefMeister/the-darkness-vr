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
  // a locked slide sits back: the hand docks on it where it is; once docked the spot stays where it was at the dock
  const float lock_now = in.slide_locked ? kLockShare * s.travel : 0.0f;
  const float slide_at = zone_ == kSlide ? lock_ : lock_now;
  float spot[kZones][3];
  for (int z = 0; z < kZones; ++z) {
    const float back = s.spot[z][kBack] + (z == kSlide ? slide_at : 0.0f);
    for (int i = 0; i < 3; ++i)
      spot[z][i] = in.right_pt[i] + s.spot[z][0] * in.right_ax[0][i] + back * in.right_ax[1][i] +
                   s.spot[z][2] * in.right_ax[2][i];
    const float dx = in.left_pt[0] - spot[z][0], dy = in.left_pt[1] - spot[z][1], dz = in.left_pt[2] - spot[z][2];
    o.dist[z] = std::sqrt(dx * dx + dy * dy + dz * dz);
    o.inside[z] = o.dist[z] <= s.reach[z];
    if ((in.shaped >> z & 1u) != 0u && in.holds != nullptr) {   // 2027-01-01: a zone with nodes asks its shape
      const float d[3] = {dx, dy, dz};
      const float local[3] = {Dot(d, in.right_ax[0]), Dot(d, in.right_ax[1]), Dot(d, in.right_ax[2])};
      o.inside[z] = in.holds(z, local, in.ctx);
    }
  }

  if (!in.grip || !in.gun || o.dist[kWell] > s.reach[kWell]) well_away_ = false;
  if (!in.grip || !in.gun) {
    zone_ = kNone;
  } else if (zone_ == kNone) {
    int best = kNone;
    for (int z = 0; z < kZones; ++z)
      if ((in.off >> z & 1u) == 0u && !(z == kWell && well_away_) && o.inside[z] &&
          (best == kNone || o.dist[z] < o.dist[best]))
        best = z;
    if (best != kNone) {
      zone_ = best;
      lock_ = lock_now;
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

  // closing and opening the hand on a worked part (never on the front grip): the left trigger on the slide; in the
  // well the magazine itself (2026-12-02: no trigger there)
  const bool close_now = (zone_ == kSlide && in.trigger) || (zone_ == kWell && in.magazine);
  const float range = s.travel - lock_now;   // what is left of the slide's travel to pull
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
    back_ = Clamp(local[kBack] - grab_[kBack], 0.0f, range);   // back along the barrel
    if (back_ >= kRackShare * range) armed_ = true;
    if (armed_ && back_ <= kHomeShare * range) {           // pushed home by hand, still closed
      o.racked = true;
      armed_ = false;
    }
  }
  float in_share = -1.0f;    // the magazine's way in, 0 = half way (just docked) .. 1 = home
  if (closed_ && zone_ == kWell) {
    const float up = local[kUp] - grab_[kUp];
    if (!seated_once_ && s.pull_out > 0.0f && up <= -s.pull_out) {   // pulled down and out: the hand leaves with it
      o.pulled_out = true;
      well_away_ = true;
      zone_ = kNone;
      closed_ = false;
    } else {
      in_share = s.push > 0.0f ? Clamp(up / s.push, 0.0f, 1.0f) : 1.0f;
      if (!seated_once_ && in_share >= 1.0f) {
        o.seated = true;
        seated_once_ = true;
      }
    }
  }

  o.zone = zone_;
  o.closed = closed_;
  o.slide_back = lock_now + (zone_ == kSlide ? back_ : 0.0f);
  o.well_in = in_share;
  for (int k = 0; k < 3; ++k) {
    float p = zone_ != kNone ? spot[zone_][k] : in.left_pt[k];
    if (zone_ == kSlide) p += back_ * in.right_ax[kBack][k];   // the hand rides the slide back
    if (in_share >= 0.0f) p -= (1.0f - in_share) * s.mag_out * in.right_ax[kUp][k];   // and the magazine up into the well
    o.left_pt[k] = p;
    for (int i = 0; i < 3; ++i)
      o.left_ax[k][i] = zone_ != kNone
                            ? rel_[k][0] * in.right_ax[0][i] + rel_[k][1] * in.right_ax[1][i] + rel_[k][2] * in.right_ax[2][i]
                            : in.left_ax[k][i];
  }
  return o;
}

}  // namespace dkparts
