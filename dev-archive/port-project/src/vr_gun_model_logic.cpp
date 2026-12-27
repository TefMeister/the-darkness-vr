// See vr_gun_model_logic.h.
#include "vr_gun_model_logic.h"

namespace dkgm {

Out Step(const In& in, const Settings& s) {
  Out o{};

  // the right-hand gun
  if (in.slide_back > 0.0f) {
    for (int i = 0; i < 3; ++i) o.rack.off[i] = in.slide_back * s.back[i];
    o.right_changes = true;
  }
  if (in.mag_move) {                              // the app's move: the magazine where its frame puts it
    for (int i = 0; i < 3; ++i) {
      o.mag.off[i] = in.mag_off[i];
      o.right_changes = o.right_changes || in.mag_off[i] != 0.0f;
    }
  } else if (in.well_in >= 0.0f) {                // the new magazine on its way in: it shows, part of the way out
    const float out = (1.0f - (in.well_in > 1.0f ? 1.0f : in.well_in)) * s.mag_out;
    for (int i = 0; i < 3; ++i) o.mag.off[i] = out * s.mag_down[i];
    o.right_changes = o.right_changes || out > 0.0f;
  } else if (!in.mag_in_gun) {
    if (in.drop_s >= 0.0f && in.drop_s < s.fall_s) {   // the old one falling out, down the handle
      const float d = 0.5f * s.fall * in.drop_s * in.drop_s;
      for (int i = 0; i < 3; ++i) o.mag.off[i] = d * s.mag_down[i];
    } else {
      o.mag.hide = true;                          // an empty well
    }
    o.right_changes = true;
  }

  // the left hand: the second pistol's magazine alone, while a magazine is carried and not yet in the well
  o.left_draw = in.mag_in_hand && in.well_in < 0.0f;
  return o;
}

Bone BoneOf(const Out& o, bool left, int b, int rack_bone, int mag_bone) {
  Bone w{};
  if (left) {
    w.hide = b != mag_bone;
    if (!w.hide)
      for (int i = 0; i < 3; ++i) w.off[i] = o.left_off[i];
    return w;
  }
  if (b == rack_bone) return o.rack;
  if (b == mag_bone) return o.mag;
  return w;
}

void LeftOff(const float mag_pivot[3], bool hand_space, const float tune[3], float out[3]) {
  for (int i = 0; i < 3; ++i) out[i] = (hand_space ? 0.0f : kLeftRef[i] - mag_pivot[i]) + tune[i];
}

void Move(float m[16], const float off[3]) {
  for (int c = 0; c < 3; ++c) m[12 + c] += off[0] * m[c] + off[1] * m[4 + c] + off[2] * m[8 + c];
}

void Fold(float m[16], const float at[3]) {
  for (int r = 0; r < 3; ++r)
    for (int c = 0; c < 3; ++c) m[4 * r + c] = 0.0f;
  for (int c = 0; c < 3; ++c) m[12 + c] = at[c];
}

}  // namespace dkgm
