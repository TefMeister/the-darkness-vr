// Tests for vr_left_rounds_logic.h (2026-12-28, DRK-069). See README.txt.
#include <cmath>
#include <cstdio>

#include "../../src/vr_left_rounds_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
bool Near(float a, float b) { return std::fabs(a - b) < 1e-4f; }
}  // namespace

int main() {
  using namespace dkrounds;
  const Loose* shot = LooseOf("shg_combat.xmd");
  const Loose* rifle = LooseOf("ww1_rifle_01.xmd");
  Check(shot && rifle && LooseOf("gun_mauser_01.xmd"), "the shotgun, the WW1 rifle and the Mauser have a piece to show");
  Check(LooseOf("gun_revolver_01.xmd") && LooseOf("gun_revolver_01.xmd")->most == 6, "the revolver shows six at the most");
  Check(!LooseOf("gun_1911.xmd") && !LooseOf(nullptr), "the magazine guns have none here");
  Check(Shown(4, false, 7) == 4 && Shown(4, false, 2) == 2, "shells: as many as go in, four at most");
  Check(Shown(4, false, 0) == 1, "something held is never drawn as nothing");
  Check(Shown(5, true, 1) == 5, "a clip is always whole");
  float a[3], b[3], sum[3] = {0, 0, 0};
  for (int i = 0; i < 4; ++i) {
    SpotOf(*shot, i, 4, a);
    for (int k = 0; k < 3; ++k) sum[k] += a[k] / 4.0f;
  }
  Check(Near(sum[0], kPalm[0]) && Near(sum[1], kPalm[1]) && Near(sum[2], kPalm[2]), "four shells: their middle is the palm");
  float least = 1e9f;
  for (int n = 2; n <= 4; ++n)
    for (int i = 0; i < n; ++i)
      for (int j = i + 1; j < n; ++j) {
        SpotOf(*shot, i, n, a);
        SpotOf(*shot, j, n, b);
        least = std::fmin(least, std::hypot(a[1] - b[1], a[2] - b[2]));
      }
  Check(least >= 0.80f, "no two shells in one another (a shell is 0.80 wide)");
  SpotOf(*shot, 2, 3, a);
  Check(Near(a[1], kPalm[1]), "the third of three lies in the middle of its row");
  SpotOf(*rifle, 0, 5, a);
  SpotOf(*rifle, 4, 5, b);
  Check(a[2] > b[2] && Near(a[2] - b[2], 4 * 0.38f) && Near(a[1], b[1]), "a clip: a column down the handle");
  const float item[16] = {0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1, 0, 10, 20, 30, 1};   // the hand's x is the world's y
  float m[16];
  const float at[3] = {1, 2, 3};
  MatrixOf(item, at, 2.0f, m);
  Check(Near(m[12], 10 - 2) && Near(m[13], 20 + 1) && Near(m[14], 30 + 3) && Near(m[15], 1), "a piece is placed along the hand's own axes");
  Check(Near(m[1], 2) && Near(m[4], -2) && Near(m[10], 2) && Near(m[3], 0), "and sized about its own middle");
  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
