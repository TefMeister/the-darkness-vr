// The Darkness VR: the fingers' bend out of what they would be inside (DRK-043). See vr_fingers_logic.h.
#include "vr_fingers_logic.h"

namespace dkfingers {

namespace {
constexpr float kNothingMm = 1.0e6f;
constexpr float kMm = 1000.0f;
}  // namespace

fm::Turn Vote(const fm::Arm& me, int f, const fm::Knuckle& k, const fm::Tube* list, int n, float lever_min_m,
              float* gap_m, int* nearest) {
  float sum = 0.0f, total = 0.0f, weight = 0.0f, levers = 0.0f;
  *gap_m = 1.0e9f;
  *nearest = -1;
  if (me.gone[f]) return {0.0f, 0.0f};
  for (int b = 0; b < fm::BONES; ++b)
    for (int o = 0; o < n; ++o) {
      fm::V pm{}, po{};
      const float g = fm::gap(me.shape[f * fm::BONES + b], list[o], pm, po);
      if (g < *gap_m) { *gap_m = g; *nearest = o; }
      if (g >= 0.0f) continue;
      total += -g;
      const fm::V way = pm - po, move = fm::cross(k.axis, pm - k.at);   // the way out; where more bend carries the point
      const float nl = fm::len(way), l = fm::len(move);
      if (nl < 1e-5f || l < lever_min_m) continue;                      // middle lines crossing, or at the knuckle: no say
      const float a = fm::dot(move * (1.0f / l), way * (1.0f / nl));
      sum += -g * a;
      weight += -g * std::fabs(a);
      levers += -g * std::fabs(a) * l;
    }
  if (total <= 0.0f) return {0.0f, 0.0f};
  return {sum / total, weight > 0.0f ? levers / weight : 0.0f};
}

Out Step(const In& in, const Settings& s, State* st) {
  Out o{};
  fm::Arm arm[kHands]{};
  for (int h = 0; h < kHands; ++h)
    if (in.hand[h].there) arm[h] = fm::build(in.hand[h].finger, in.hand[h].wrist, in.hand[h].elbow, s.sizes);
  for (int h = 0; h < kHands; ++h) {
    const Hand& me = in.hand[h];
    const Hand& other = in.hand[1 - h];
    // the list this hand's fingers can meet: the other arm's shapes first (so a number under 17 is fingermath's own
    // shape number), then the hand's own things
    fm::Tube list[fm::SHAPES + fm::EXTRA_MAX + kThings];
    int id[fm::SHAPES + fm::EXTRA_MAX + kThings];
    int n = 0;
    if (s.on == 1 && me.there && !me.skip_arm) {
      if (s.arm == 1 && other.there)
        for (int sh = 0; sh < fm::SHAPES; ++sh) {
          if (sh < fm::PALM && arm[1 - h].gone[sh / fm::BONES]) continue;
          list[n] = arm[1 - h].shape[sh];
          id[n++] = sh;
        }
      if (s.spheres == 1 && other.there)   // the other arm's added zone spheres: more shapes of that arm (Village's Arm::extra)
        for (int e = 0; e < other.extras && e < fm::EXTRA_MAX; ++e) {
          list[n] = other.extra[e];
          id[n++] = kWithSphere + e;
        }
      for (int t = 0; t < me.things && t < kThings; ++t) {
        const bool is_gun = me.thing_id[t] == kWithGun || me.thing_id[t] >= kWithGunShape;
        if (is_gun ? s.gun != 1 : s.snakes != 1) continue;
        list[n] = me.thing[t];
        id[n++] = me.thing_id[t];
      }
    }
    for (int f = 0; f < fm::FINGERS; ++f) {
      float& bend = st->bend[h][f];
      o.gap_mm[h][f] = kNothingMm;
      o.with[h][f] = -1;
      const float max_deg = f == fm::FINGERS - 1 ? s.thumb_max_deg : s.max_deg;
      if (n == 0 || arm[h].gone[f]) {   // nothing to meet (or switched off): the finger runs back to its pose
        bend += bend > 0.0f ? -std::fmin(s.rule.back_max, bend) : std::fmin(s.rule.back_max, -bend);
      } else {
        float gap_m = 0.0f;
        int nearest = -1;
        const fm::Knuckle k{me.finger[f][0], me.axis[f]};
        const fm::Turn t = Vote(arm[h], f, k, list, n, s.rule.lever_min_m, &gap_m, &nearest);
        o.gap_mm[h][f] = gap_m * kMm;
        o.with[h][f] = nearest >= 0 ? id[nearest] : -1;
        o.along[h][f] = t.along;
        o.lever_m[h][f] = t.lever_m;
        bend = fm::bend_next(bend, gap_m * kMm, t.lever_m, t.along, max_deg, s.rule);
      }
      o.bend[h][f] = bend;
    }
  }
  return o;
}

}  // namespace dkfingers
