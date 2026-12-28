// Tests for vr_lean_logic.cpp (2026-12-28, DRK-095). See README.txt.
#include <cmath>
#include <cstdio>

#include "../../src/vr_lean_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
constexpr float kRad = 3.14159265f / 180.0f;
constexpr float kNeck = 0.09f;

void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
bool Is(const dklean::Lean& l, float r, float u, float f, float tol = 0.0005f) {
  const bool ok = std::fabs(l.right - r) < tol && std::fabs(l.up - u) < tol && std::fabs(l.fwd - f) < tol;
  if (!ok) std::printf("       got %.4f %.4f %.4f, wanted %.4f %.4f %.4f\n", l.right, l.up, l.fwd, r, u, f);
  return ok;
}
struct Pose { float q[4], p[3]; };
// a head whose neck stands at (x, z), eyes at height y, turned `right_deg` to its right (about -y)
Pose Head(float x, float y, float z, float right_deg) {
  const float a = -right_deg * kRad;
  Pose h{{0, std::sin(a / 2), 0, std::cos(a / 2)}, {x + kNeck * std::sin(right_deg * kRad), y, z - kNeck * std::cos(right_deg * kRad)}};
  return h;
}
dklean::Lean Go(dklean::Head& h, const Pose& p, float turned = 0.0f) {
  const dklean::Settings s;
  return h.Step(p.q, p.p, turned, s);
}
}  // namespace

int main() {
  dklean::Settings s;
  {
    dklean::Head h;
    Check(Is(Go(h, Head(1.0f, 1.7f, -2.0f, 0)), 0, 0, 0), "where he stands when it goes on is no lean");
    Check(Is(Go(h, Head(1.1f, 1.7f, -2.0f, 0)), 0.1f, 0, 0), "10 cm to the right");
    Check(Is(Go(h, Head(1.0f, 1.7f, -2.2f, 0)), 0, 0, 0.2f), "20 cm forward (the room's -z)");
    Check(Is(Go(h, Head(1.0f, 1.3f, -2.0f, 0)), 0, -0.4f, 0), "40 cm down");
    Check(Is(Go(h, Head(1.0f, 1.75f, -2.0f, 0)), 0, 0.05f, 0), "5 cm up");
    Check(Is(Go(h, Head(1.0f, 1.7f, -2.0f, 90)), kNeck, 0, -kNeck), "a head only turned right: the eyes swing round the neck");
  }
  {
    dklean::Head h;
    Go(h, Head(0, 1.7f, 0, 40));
    Check(Is(Go(h, Head(0, 1.7f, 0, 0)), 0, 0, 0), "switched on with the head turned: straight ahead is no lean all the same");
  }
  {
    // the body turned 90 degrees right by itself: the room is turned back, so the room's right is the body's forward
    dklean::Head h;
    Go(h, Head(0, 1.7f, 0, 90), 90);
    Check(Is(Go(h, Head(0.1f, 1.7f, 0, 90), 90), 0, 0, 0.1f), "the body turned 90 degrees right: the room's right is its forward");
    Check(Is(Go(h, Head(0, 1.7f, 0.1f, 90), 90), 0.1f, 0, 0), "... and what was behind him is its right");
  }
  {
    dklean::Head h;
    Go(h, Head(0, 1.7f, 0, 0));
    const dklean::Lean far_right = Go(h, Head(2.0f, 1.7f, 0, 0)), far_down = Go(h, Head(0, 0.2f, 0, 0)), up = Go(h, Head(0, 2.5f, 0, 0));
    Check(far_right.right <= s.max_flat + 1e-5f && far_right.right > s.max_flat - 0.001f, "2 m to the side stops at the limit");
    Check(-far_down.up <= s.max_down + 1e-5f && -far_down.up > s.max_down - 0.001f, "to the floor: its own limit");
    Check(up.up <= s.max_up + 1e-5f && up.up > s.max_up - 0.001f, "up: its own limit");
    const dklean::Lean slant = Go(h, Head(2.0f, 1.7f, -2.0f, 0));
    Check(std::fabs(std::sqrt(slant.right * slant.right + slant.fwd * slant.fwd) - s.max_flat) < 0.001f && std::fabs(slant.right - slant.fwd) < 0.001f,
          "slantwise: the limit counts both together and keeps the way");
    float last = -1.0f, most_step = 0.0f;
    bool rises = true;
    for (int i = 0; i <= 60; ++i) {
      const float r = Go(h, Head(0.01f * i, 1.7f, 0, 0)).right;
      if (r < last - 1e-6f) rises = false;
      if (i > 0) most_step = std::fmax(most_step, r - last);
      last = r;
    }
    Check(rises && most_step < 0.0101f, "into the limit without a jump");
    h.Reset();
    Check(Is(Go(h, Head(5.0f, 1.2f, 3.0f, 20)), kNeck * std::sin(20 * kRad), 0, kNeck * std::cos(20 * kRad) - kNeck), "reset: here is upright now");
  }
  Check(dklean::Limit(0.1f, 0.0f, 0.05f) == 0.0f && dklean::Limit(0.02f, 0.03f, 0.05f) < 0.03f, "a limit of nothing, and one smaller than the easing");
  std::printf("%d passed\nFAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
