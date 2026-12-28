// Tests for vr_fire_rate_logic.h (2026-12-28, DRK-081). See README.txt.
#include <cstdio>

#include "../../src/vr_fire_rate_logic.h"

namespace {
int g_fail = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  if (!ok) ++g_fail;
}
float RateOver(float wanted, int gap, int shots) {
  dkrate::Pace p;
  int ticks = 0;
  for (int i = 0; i < shots; ++i) ticks += gap + p.Extra(wanted, gap);
  return dkrate::kTicksASecond * static_cast<float>(shots) / static_cast<float>(ticks);
}
bool Near(float a, float b) { return std::fabs(a - b) < 0.02f; }
}  // namespace

int main() {
  dkrate::Pace p;
  Check(p.Extra(0.0f, 3) == 0, "0 = the game's own rate");
  Check(p.Extra(10.0f, 3) == 0 && p.Extra(15.0f, 3) == 0, "never faster than the game");
  Check(Near(RateOver(7.5f, 3, 1000), 7.5f), "a whole tick more: 7.5 a second");
  Check(Near(RateOver(7.0f, 3, 1000), 7.0f), "between two gaps: 7 a second over a thousand shots");
  Check(Near(RateOver(6.0f, 4, 1000), 6.0f), "the tactical rifle at 6");
  Check(Near(RateOver(10.0f, 2, 1000), 10.0f), "the SMG at 10");
  dkrate::Pace q;
  int least = 99, most = 0;
  for (int i = 0; i < 200; ++i) { const int e = q.Extra(7.0f, 3); least = e < least ? e : least; most = e > most ? e : most; }
  Check(least == 1 && most == 2, "even: no shot waits more than one tick longer than another");
  q.Extra(0.0f, 3);
  Check(q.owed == 0.0f, "switched off, nothing is owed any more");
  std::printf("FAILS=%d\n", g_fail);
  return g_fail;
}
