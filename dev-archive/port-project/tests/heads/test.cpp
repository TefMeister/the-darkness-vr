// Tests for vr_heads_logic.cpp (2026-12-02). See README.txt.
#include <cmath>
#include <cstdio>

#include "../../src/vr_heads_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
float Len(const float v[3]) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
bool Near(float a, float b, float tol) { return std::fabs(a - b) <= tol; }

// a neck standing straight up from the shoulder: joint j at z = 1.2 * j, the snout 4 in front of the head (+x)
dkheads::In Neck() {
  dkheads::In in{};
  for (int j = 0; j < dkheads::kChain; ++j) { in.joint[j][0] = 0; in.joint[j][1] = 0; in.joint[j][2] = 1.2f * j; }
  in.snout[0] = 4.0f; in.snout[1] = 0; in.snout[2] = 12.0f;
  in.dt = 1.0f / 90.0f;
  return in;
}
void Hand(dkheads::In* in, int h, float x, float y, float z) {
  in->hand[h] = true; in->hand_pt[h][0] = x; in->hand_pt[h][1] = y; in->hand_pt[h][2] = z;
}
}  // namespace

int main() {
  // the geometry tests below were worked out by hand on b068's values: keep them on those (gain 1, no hold)
  dkheads::Settings s;
  s.hand_r = 2.0f; s.neck_r = 1.6f; s.head_r = 2.8f; s.max_push = 7.0f; s.gain = 1.0f; s.hold = 0.0f;
  float t[dkheads::kChain][3];
  int joint; float depth;

  std::printf("which push a bone takes\n");
  Check(dkheads::ChainOf(0) == -1, "the root bone 0 is never moved");
  Check(dkheads::ChainOf(1) == 0 && dkheads::ChainOf(10) == 9 && dkheads::ChainOf(11) == 10, "bones 1..11 are the chain");
  Check(dkheads::ChainOf(12) == 10 && dkheads::ChainOf(25) == 10 && dkheads::ChainOf(34) == 10 && dkheads::ChainOf(41) == 10 &&
        dkheads::ChainOf(47) == 10, "the eyes, the jaw, the snout and bone 47 go with the head");
  Check(dkheads::ChainOf(35) == 2 && dkheads::ChainOf(36) == 5 && dkheads::ChainOf(37) == 7 && dkheads::ChainOf(38) == 9 &&
        dkheads::ChainOf(46) == 0, "the neck's side bones go with their parents (3, 6, 8, 10, 1)");
  Check(dkheads::ChainOf(48) == -1 && dkheads::ChainOf(-1) == -1, "out of range: not moved");

  std::printf("no hand, or a hand far away\n");
  dkheads::In in = Neck();
  dkheads::Target(in, s, t, &joint, &depth);
  Check(joint == -1 && depth == 0.0f && Len(t[10]) == 0.0f, "no hand: no push");
  Hand(&in, 1, 30.0f, 0, 12.0f);
  dkheads::Target(in, s, t, &joint, &depth);
  Check(joint == -1 && Len(t[10]) == 0.0f, "a hand 30 away: no push");
  in = Neck(); Hand(&in, 0, 0, s.head_r + s.hand_r + 0.01f, 12.0f);
  dkheads::Target(in, s, t, &joint, &depth);
  Check(joint == -1, "a hand just outside the two balls: no push");

  std::printf("a hand in the head\n");
  in = Neck(); Hand(&in, 1, 0, 3.0f, 12.0f);          // 3 to the side of the head bone; the balls are 2.8 + 2.0
  dkheads::Target(in, s, t, &joint, &depth);
  Check(joint == 10 && Near(depth, 1.8f, 1e-4f), "the head is touched, 1.8 deep");
  Check(t[10][1] < 0.0f && Near(t[10][0], 0.0f, 0.5f) , "the head goes AWAY from the hand (-y)");
  Check(Len(t[10]) >= 1.8f - 1e-4f, "by at least the overlap");
  Check(Len(t[0]) == 0.0f, "the root joint stays put");
  bool taper = true;
  for (int j = 1; j < dkheads::kChain; ++j) taper = taper && Len(t[j]) >= Len(t[j - 1]) - 1e-5f;
  Check(taper, "each joint toward the head moves at least as far as the one before");
  Check(Len(t[5]) < 0.5f * Len(t[10]), "the middle of the neck moves less than half as far as the head");

  std::printf("a hand in the neck\n");
  in = Neck(); Hand(&in, 0, 2.5f, 0, 6.0f);           // beside joint 5 (z 6.0); the balls are 1.6 + 2.0
  dkheads::Target(in, s, t, &joint, &depth);
  Check(joint == 5 && Near(depth, 1.1f, 1e-4f), "joint 5 is the deepest, 1.1 deep");
  Check(t[5][0] < 0.0f, "it goes away from the hand (-x)");
  Check(Near(t[10][0], t[5][0], 0.8f) && t[10][0] <= t[5][0] + 1e-5f, "the head beyond it is carried along");
  Check(Len(t[0]) == 0.0f && Len(t[1]) < Len(t[5]), "the root end stays, the joints below follow less");

  std::printf("two hands, and the limit\n");
  in = Neck(); Hand(&in, 0, 0, 3.0f, 12.0f); Hand(&in, 1, 0, -3.0f, 12.0f);
  dkheads::Target(in, s, t, &joint, &depth);
  Check(Near(t[10][1], 0.0f, 1e-4f), "a hand on each side of the head: the pushes cancel");
  in = Neck(); Hand(&in, 0, 0.0f, 0.0f, 12.0f);      // right inside the head bone
  dkheads::Target(in, s, t, &joint, &depth);
  Check(Len(t[10]) <= s.max_push + 1e-4f && Len(t[10]) > 0.0f, "a hand in the very middle: pushed, never past the limit");
  in = Neck(); Hand(&in, 1, 6.0f, 0, 12.0f);          // in front of the snout (x 4): 2 from it
  dkheads::Target(in, s, t, &joint, &depth);
  Check(joint == 10 && t[10][0] < 0.0f, "a hand at the snout pushes the head back");

  std::printf("the spring\n");
  dkheads::State st;
  in = Neck(); Hand(&in, 1, 0, 3.0f, 12.0f);
  dkheads::Out o = dkheads::Step(in, s, &st);
  Check(o.touched && o.touching, "the first step with a hand in: touched");
  Check(Len(o.off[10]) < 0.5f, "the head does not jump there in one frame");
  o = dkheads::Step(in, s, &st);
  Check(!o.touched && o.touching, "the second step: still touching, not a new touch");
  for (int i = 0; i < 90; ++i) o = dkheads::Step(in, s, &st);     // one second held
  dkheads::Target(in, s, t, &joint, &depth);
  Check(Near(o.off[10][1], t[10][1], 0.05f), "held for a second: the head rests at the pushed place");
  in.hand[1] = false;
  float most = 0.0f; bool past = false;
  for (int i = 0; i < 180; ++i) {
    o = dkheads::Step(in, s, &st);
    if (o.off[10][1] > 0.0f) past = true;
    if (i > 150 && Len(o.off[10]) > most) most = Len(o.off[10]);
  }
  Check(!o.touching, "the hand gone: not touching");
  Check(past, "it swings a little past the middle on the way back (a spring, not a slide)");
  Check(most < 0.02f, "two seconds later it is back and still");
  in = Neck(); Hand(&in, 1, 0, 3.0f, 12.0f); in.dt = 5.0f;
  dkheads::State st2;
  o = dkheads::Step(in, s, &st2);
  Check(Len(o.off[10]) <= s.max_push + 1e-4f && std::isfinite(o.off[10][1]), "a 5 s gap (a load): no blow-up");
  in.dt = 0.0f;
  dkheads::State st3;
  o = dkheads::Step(in, s, &st3);
  Check(Len(o.off[10]) == 0.0f, "no time passed: nothing moves yet");

  std::printf("b069: the shipped values, the flinch and the hold (Tefa 2026-12-03: b068 \"did not react to touch\")\n");
  const dkheads::Settings d;   // the shipped defaults
  Check(d.hand_r > 2.0f && d.neck_r > 1.6f && d.head_r > 2.8f, "the balls are bigger than b068's");
  in = Neck(); Hand(&in, 1, 0, 6.0f, 12.0f);          // 6 to the side of the head: outside b068's 4.8, inside 3 + 4
  dkheads::Target(in, s, t, &joint, &depth);
  Check(joint == -1, "b068's values: a hand 6 to the side of the head is no touch");
  dkheads::Target(in, d, t, &joint, &depth);
  Check(joint == 10 && Near(depth, 1.0f, 1e-4f), "the shipped values: the same hand is a touch, 1.0 deep");
  Check(Near(Len(t[10]), d.gain * depth, 1e-3f) && Len(t[10]) > depth, "the head is asked away by gain x the overlap");
  in = Neck(); Hand(&in, 1, 0, 0.5f, 12.0f);          // deep in the head
  dkheads::Target(in, d, t, &joint, &depth);
  Check(Len(t[10]) <= d.max_push + 1e-4f, "a deep hand: never past the limit");
  dkheads::State sh;
  in = Neck(); Hand(&in, 1, 0, 5.0f, 12.0f);          // 2 deep with the shipped values
  for (int i = 0; i < 45; ++i) o = dkheads::Step(in, d, &sh);       // half a second in the head
  const float away = Len(o.off[10]);
  Check(away > 2.0f, "half a second touched: the head has gone further than the overlap");
  in.hand[1] = false;
  bool ended_early = false;
  for (int i = 0; i < 27; ++i) { o = dkheads::Step(in, d, &sh); ended_early = ended_early || o.ended; }   // 0.3 s
  Check(!ended_early && Len(o.off[10]) > 0.8f * away, "the hand gone 0.3 s: the head still holds away");
  bool ended = false; float peak = 0.0f;
  for (int i = 0; i < 9; ++i) { o = dkheads::Step(in, d, &sh); if (o.ended) { ended = true; peak = o.peak; } }
  Check(ended && peak >= away - 1e-3f, "the hold ends once, with the furthest push reported");
  for (int i = 0; i < 180; ++i) o = dkheads::Step(in, d, &sh);
  Check(Len(o.off[10]) < 0.05f && !o.ended, "two seconds later it is back, and no second end");

  std::printf("PASSES=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
