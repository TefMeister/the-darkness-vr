// Tests for vr_fingers_logic.cpp (2026-12-17, DRK-043). See README.txt.
#include <cmath>
#include <cstdio>

#include "../../src/vr_fingers_logic.h"

namespace {
using namespace dkfingers;
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
fm::V Rot(fm::V p, fm::V at, fm::V axis, float deg) {   // p turned about the line through `at` along `axis` (unit)
  const float a = deg * 3.14159265f / 180.0f, c = std::cos(a), s = std::sin(a);
  const fm::V v = p - at;
  const fm::V r = v * c + fm::cross(axis, v) * s + axis * (fm::dot(axis, v) * (1.0f - c));
  return at + r;
}
// A flat hand: the wrist at `w`, fingers along `dir` (unit), the four fingers side by side along `side`, the bending
// line = side. Bones 4 / 2.5 / 2 cm. `bend` (degrees per finger) turns each joint about its own line, shared
// 1 / 0.8 / 0.6 as the game side does.
Hand Flat(fm::V w, fm::V dir, fm::V side, const float bend[fm::FINGERS]) {
  Hand h{};
  h.there = true;
  h.wrist = w;
  h.elbow = w - dir * 0.25f;
  const float share[3] = {1.0f, 0.8f, 0.6f}, bone[3] = {0.04f, 0.025f, 0.02f};
  for (int f = 0; f < fm::FINGERS; ++f) {
    const float off = f == 4 ? -0.035f : 0.02f * static_cast<float>(f) - 0.03f;
    fm::V at = w + dir * (f == 4 ? 0.03f : 0.09f) + side * off;
    fm::V d = dir;
    h.axis[f] = side;
    for (int j = 0; j < 3; ++j) {
      d = Rot(d, fm::V{0, 0, 0}, side, bend ? bend[f] * share[j] : 0.0f);
      h.finger[f][j] = at;
      at = at + d * bone[j];
    }
  }
  return h;
}
const float kNone[fm::FINGERS] = {0, 0, 0, 0, 0};
}  // namespace

int main() {
  Settings s;
  std::printf("the vote over a list is fingermath's own vote\n");
  {
    const Hand a = Flat({0, 0, 0}, {1, 0, 0}, {0, 1, 0}, kNone);
    const Hand b = Flat({0.16f, -0.02f, 0.012f}, {-1, 0, 0}, {0, 1, 0}, kNone);   // the other hand, fingertips into a's fingers
    const fm::Arm aa = fm::build(a.finger, a.wrist, a.elbow, s.sizes), ab = fm::build(b.finger, b.wrist, b.elbow, s.sizes);
    bool same = true, any = false;
    for (int f = 0; f < fm::FINGERS; ++f) {
      const fm::Knuckle k{a.finger[f][0], a.axis[f]};
      const fm::Turn t0 = fm::turn_of(aa, ab, f, k, s.rule.lever_min_m);
      float gap; int nearest;
      const fm::Turn t1 = Vote(aa, f, k, ab.shape, fm::SHAPES, s.rule.lever_min_m, &gap, &nearest);
      const fm::Gaps g = fm::measure(aa, ab);
      if (t0.along != t1.along || t0.lever_m != t1.lever_m || std::fabs(g.gap[f] - gap) > 1e-7f || g.with[f] != nearest) same = false;
      if (t0.along != 0.0f) any = true;
    }
    Check(same, "along, lever, gap and nearest shape equal turn_of() and measure() for all five fingers");
    Check(any, "(and the case does overlap: at least one finger has a say)");
  }

  std::printf("a finger laid into the other forearm bends out of it and comes back\n");
  {
    State st;
    float bl[fm::FINGERS] = {0, 0, 0, 0, 0};
    In in{};
    // the right arm: its forearm along y, lying across the left hand's finger ends, 3 cm under them
    in.hand[1] = Flat({0.16f, 0.20f, -0.030f}, {0, 1, 0}, {1, 0, 0}, kNone);
    float first = 0, last = 0, worst_back = 0, prev = -1e9f;
    for (int frame = 0; frame < 90; ++frame) {
      in.hand[0] = Flat({0, 0, 0}, {1, 0, 0}, {0, 1, 0}, bl);
      const Out o = Step(in, s, &st);
      float deepest = 1e9f;
      for (int f = 0; f < 4; ++f) deepest = std::fmin(deepest, o.gap_mm[0][f]);
      if (frame == 0) first = deepest;
      if (frame > 0 && deepest < prev - 0.5f) worst_back = std::fmax(worst_back, prev - deepest);
      prev = last = deepest;
      for (int f = 0; f < fm::FINGERS; ++f) bl[f] = o.bend[0][f];
    }
    Check(first < -5.0f, "at first the fingers are well inside the forearm");
    Check(last > -1.0f && last < 6.0f, "after a second they rest at its surface (within 1 mm in, 6 mm out)");
    Check(worst_back < 0.6f, "on the way the gap never falls back by more than half a millimetre (no swing)");
    float most = 0;
    for (int f = 0; f < 4; ++f) most = std::fmax(most, std::fabs(bl[f]));
    Check(most > 3.0f && most <= s.max_deg, "some finger is bent, none past its limit");
    in.hand[1] = Flat({0.10f, 0.20f, -0.40f}, {0, 1, 0}, {1, 0, 0}, kNone);   // the arm taken away
    for (int frame = 0; frame < 120; ++frame) {
      in.hand[0] = Flat({0, 0, 0}, {1, 0, 0}, {0, 1, 0}, bl);
      const Out o = Step(in, s, &st);
      for (int f = 0; f < fm::FINGERS; ++f) bl[f] = o.bend[0][f];
    }
    most = 0;
    for (int f = 0; f < fm::FINGERS; ++f) most = std::fmax(most, std::fabs(bl[f]));
    Check(most == 0.0f, "the arm away: every finger is back at its pose, exactly");
  }

  std::printf("two hands' fingers in each other share the overlap\n");
  {
    State st;
    float bl[fm::FINGERS] = {0, 0, 0, 0, 0}, br[fm::FINGERS] = {0, 0, 0, 0, 0};
    float swing = 0, prev = 0, last = 0;
    for (int frame = 0; frame < 120; ++frame) {
      In in{};
      in.hand[0] = Flat({0, 0, 0}, {1, 0, 0}, {0, 1, 0}, bl);
      in.hand[1] = Flat({0.02f, 0.02f, -0.012f}, {0, 1, 0}, {-1, 0, 0}, br);   // crossed over the left one's fingers
      const Out o = Step(in, s, &st);
      float deepest = 1e9f;
      for (int f = 0; f < 4; ++f) deepest = std::fmin(deepest, std::fmin(o.gap_mm[0][f], o.gap_mm[1][f]));
      if (frame > 60) swing = std::fmax(swing, std::fabs(deepest - prev));
      prev = last = deepest;
      for (int f = 0; f < fm::FINGERS; ++f) { bl[f] = o.bend[0][f]; br[f] = o.bend[1][f]; }
    }
    Check(last > -1.5f, "they come to rest out of each other (within 1.5 mm)");
    Check(swing < 0.3f, "and hold still there: the gap moves under 0.3 mm a frame in the second half");
  }

  std::printf("the thumb, the gun, the heads, the switches\n");
  {
    State st;
    In in{};
    in.hand[0] = Flat({0, 0, 0}, {1, 0, 0}, {0, 1, 0}, kNone);
    // a thick tube right through the thumb's bones, a little under them
    in.hand[0].things = 1;
    in.hand[0].thing[0] = {{0.03f, -0.10f, -0.03f}, {0.12f, -0.035f, -0.03f}, 0.03f};
    in.hand[0].thing_id[0] = kWithHead + 4;
    Out o{};
    for (int frame = 0; frame < 200; ++frame) o = Step(in, s, &st);   // the hand not re-posed: the bend runs to its limit
    Check(o.with[0][4] == kWithHead + 4, "the thumb's nearest thing is reported by its own number");
    Check(std::fabs(o.bend[0][4]) <= s.thumb_max_deg + 1e-4f && std::fabs(o.bend[0][4]) > 1.0f, "the thumb bends, never past its own small limit");
    Settings off = s;
    off.snakes = 0;
    State st2;
    const Out o2 = Step(in, off, &st2);
    Check(o2.bend[0][4] == 0.0f && o2.with[0][4] == -1, "heads switched off: the same tube bends nothing");
    in.hand[0].thing_id[0] = kWithGun;
    State st3;
    const Out o3 = Step(in, off, &st3);
    Check(o3.bend[0][4] != 0.0f && o3.with[0][4] == kWithGun, "as the gun it still does (the gun's own switch)");
    off.gun = 0;
    State st4;
    Check(Step(in, off, &st4).bend[0][4] == 0.0f, "the gun switched off too: nothing");
    in.hand[0].skip_arm = true;
    State st5;
    Check(Step(in, s, &st5).bend[0][4] == 0.0f, "a hand that is docked on the gun bends to nothing");
    Settings none = s;
    none.on = 0;
    in.hand[0].skip_arm = false;
    State st6;
    st6.bend[0][1] = 10.0f;
    const Out o6 = Step(in, none, &st6);
    Check(o6.bend[0][1] == 10.0f - s.rule.back_max, "everything off: a bent finger runs back at the back speed");
  }

  std::printf("\nPASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
