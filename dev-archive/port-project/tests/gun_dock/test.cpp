// Tests for the left-hand dock (src/vr_gun_dock.cpp, DRK-004), on the shipped file. Plain main, no framework.
// The ground truth is built here on its own: a turn about an axis by Rodrigues' formula, applied to each vector.
#include "../../src/vr_gun_dock.h"

#include <cmath>
#include <cstdio>

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}

// v turned about the unit axis k by a radians (Rodrigues)
void Turn(const float k[3], float a, const float v[3], float out[3]) {
  const float c = std::cos(a), s = std::sin(a);
  const float kxv[3] = {k[1] * v[2] - k[2] * v[1], k[2] * v[0] - k[0] * v[2], k[0] * v[1] - k[1] * v[0]};
  const float kv = k[0] * v[0] + k[1] * v[1] + k[2] * v[2];
  for (int i = 0; i < 3; ++i) out[i] = v[i] * c + kxv[i] * s + k[i] * kv * (1.0f - c);
}
void TurnAxes(const float k[3], float a, const float in[3][3], float out[3][3]) {
  for (int r = 0; r < 3; ++r) Turn(k, a, in[r], out[r]);
}
float Diff3(const float a[3], const float b[3]) {
  float m = 0;
  for (int i = 0; i < 3; ++i) m = std::fmax(m, std::fabs(a[i] - b[i]));
  return m;
}
float Diff33(const float a[3][3], const float b[3][3]) {
  float m = 0;
  for (int r = 0; r < 3; ++r) m = std::fmax(m, Diff3(a[r], b[r]));
  return m;
}
void Copy33(const float a[3][3], float b[3][3]) {
  for (int r = 0; r < 3; ++r)
    for (int i = 0; i < 3; ++i) b[r][i] = a[r][i];
}
float Dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

const float kEps = 1e-4f;
}  // namespace

int main() {
  using namespace dkdock;
  Settings s;
  const float ident[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  const float ax1[3] = {0.26726f, 0.53452f, 0.80178f};   // (1 2 3) / sqrt(14)
  const float ax2[3] = {0.0f, 0.6f, 0.8f};

  // the right controller: some turned pose; the left: another
  In in{};
  TurnAxes(ax1, 0.7f, ident, in.right_ax);
  TurnAxes(ax2, -1.1f, ident, in.left_ax);
  in.right_pt[0] = 100; in.right_pt[1] = -50; in.right_pt[2] = 30;
  float spot[3];
  for (int i = 0; i < 3; ++i)
    spot[i] = in.right_pt[i] + s.spot[0] * in.right_ax[0][i] + s.spot[1] * in.right_ax[1][i] + s.spot[2] * in.right_ax[2][i];
  for (int i = 0; i < 3; ++i) in.left_pt[i] = spot[i] + (i == 0 ? 3.0f : 0.0f);   // 3 units from the spot
  in.gun = true;

  Dock d;
  // 1. no grip: nothing changes
  in.grip = false;
  Out o = d.Step(in, s);
  Check(!o.docked && Diff3(o.left_pt, in.left_pt) < kEps && Diff33(o.left_ax, in.left_ax) < kEps, "no grip: the hand is the controller's own");
  Check(std::fabs(o.dist - 3.0f) < kEps, "the distance to the spot is reported (3 units)");

  // 2. grip but out of reach: not docked; then come near with the grip still held: docked
  in.grip = true;
  float near_pt[3];
  for (int i = 0; i < 3; ++i) { near_pt[i] = in.left_pt[i]; in.left_pt[i] = spot[i] + (i == 1 ? s.reach + 1.0f : 0.0f); }
  o = d.Step(in, s);
  Check(!o.docked, "grip held out of reach: not docked");
  for (int i = 0; i < 3; ++i) in.left_pt[i] = near_pt[i];
  o = d.Step(in, s);
  Check(o.docked, "coming within reach with the grip held: docked");
  Check(Diff3(o.left_pt, spot) < kEps, "docked: the hand sits on the spot");
  Check(Diff33(o.left_ax, in.left_ax) < kEps, "docked: the hand keeps the turn it had at that moment");
  float left0[3][3];
  Copy33(in.left_ax, left0);

  // 3. the gun turns and moves, the left controller wanders off: the hand rides with the gun as one piece
  const float q[3] = {0.48f, -0.6f, 0.64f};
  float worst_pt = 0, worst_ax = 0, worst_sq = 0;
  bool stayed = true;
  for (int n = 1; n <= 40; ++n) {
    const float a = 0.15f * n;
    In t = in;
    TurnAxes(ax1, 0.7f, ident, t.right_ax);
    float turned[3][3];
    TurnAxes(q, a, t.right_ax, turned);
    Copy33(turned, t.right_ax);
    t.right_pt[0] = 100 + 2.0f * n; t.right_pt[1] = -50 - n; t.right_pt[2] = 30 + 0.5f * n;
    t.left_pt[0] = 9000; t.left_pt[1] = 9000; t.left_pt[2] = 9000;        // far away
    TurnAxes(ax2, 0.3f * n, ident, t.left_ax);                             // and turning on its own
    o = d.Step(t, s);
    stayed = stayed && o.docked;
    float want_pt[3], want_ax[3][3];
    for (int i = 0; i < 3; ++i)
      want_pt[i] = t.right_pt[i] + s.spot[0] * t.right_ax[0][i] + s.spot[1] * t.right_ax[1][i] + s.spot[2] * t.right_ax[2][i];
    TurnAxes(q, a, left0, want_ax);                                        // the same turn the gun made, on the hand's dock-time axes
    worst_pt = std::fmax(worst_pt, Diff3(o.left_pt, want_pt));
    worst_ax = std::fmax(worst_ax, Diff33(o.left_ax, want_ax));
    for (int r = 0; r < 3; ++r)
      for (int c = 0; c < 3; ++c)
        worst_sq = std::fmax(worst_sq, std::fabs(Dot(o.left_ax[r], o.left_ax[c]) - (r == c ? 1.0f : 0.0f)));
  }
  Check(stayed, "docked through 40 steps with the left controller far away");
  std::printf("  worst over the 40 steps: place %.6f units, axes %.6f, squareness %.6f\n", worst_pt, worst_ax, worst_sq);
  Check(worst_pt < 1e-3f, "the hand's place is the spot on the moved gun");
  Check(worst_ax < 1e-4f, "the hand's axes made the same turn as the gun");
  Check(worst_sq < 1e-4f, "the hand's axes stay unit and square");

  // 4. letting the grip go frees the hand at once
  in.grip = false;
  o = d.Step(in, s);
  Check(!o.docked && Diff3(o.left_pt, in.left_pt) < kEps && Diff33(o.left_ax, in.left_ax) < kEps, "grip let go: free at once");

  // 5. squeezing while already within reach docks too, with the NEW turn against the gun
  In u = in;
  u.grip = true;
  TurnAxes(ax1, 2.0f, ident, u.left_ax);
  o = d.Step(u, s);
  Check(o.docked && Diff33(o.left_ax, u.left_ax) < kEps, "docking again takes the hand's turn of that moment");

  // 6. the gun gone: free, even with the grip held
  u.gun = false;
  o = d.Step(u, s);
  Check(!o.docked && Diff3(o.left_pt, u.left_pt) < kEps, "no gun in the right hand: no dock");

  // 7. exactly at the reach's edge
  Dock e;
  In v = in;
  v.grip = true;
  for (int i = 0; i < 3; ++i) v.left_pt[i] = spot[i] + (i == 2 ? s.reach - 0.01f : 0.0f);
  Check(e.Step(v, s).docked, "just inside the reach: docked");
  Dock f;
  for (int i = 0; i < 3; ++i) v.left_pt[i] = spot[i] + (i == 2 ? s.reach + 0.01f : 0.0f);
  Check(!f.Step(v, s).docked, "just outside the reach: not docked");

  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
