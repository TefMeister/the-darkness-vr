// Tests for vr_gun_sounds_logic.h (2026-12-28, DRK-079). See README.txt.
#include <cstdio>
#include <initializer_list>

#include "../../src/vr_gun_sounds_logic.h"

namespace {
int g_fail = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  if (!ok) ++g_fail;
}
struct Count { int back = 0, home = 0; };
Count Run(std::initializer_list<float> way) {
  dksound::Stroke s;
  Count c;
  for (float p : way) {
    const auto said = s.Step(p);
    c.back += said == dksound::Stroke::kWentBack;
    c.home += said == dksound::Stroke::kWentHome;
  }
  return c;
}
bool Is(const Count& c, int back, int home) { return c.back == back && c.home == home; }
}  // namespace

int main() {
  Check(Is(Run({0, 0.3f, 0.7f, 0.9f, 1, 0.5f, 0}), 1, 1), "a whole stroke: once back, once home");
  Check(Is(Run({0, 0.4f, 0.7f, 0.4f, 0}), 0, 0), "a half pull says nothing");
  Check(Is(Run({0, 1, 0.79f, 0.81f, 0.7f, 0.9f, 0.1f}), 1, 1), "a hand trembling at the back: still once");
  Check(Is(Run({0, 1, 0}), 1, 1), "let go: it springs home at once");
  Check(Is(Run({0, 1, 0, 1, 0}), 2, 2), "two strokes: twice");
  Check(Is(Run({1, 1, 1}), 1, 0), "held back: no home yet");
  std::printf("FAILS=%d\n", g_fail);
  return g_fail;
}
