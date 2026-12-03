// Tests for vr_two_hand_logic.cpp (2026-12-03, DRK-024). See README.txt.
#include <cmath>
#include <cstdio>

#include "../../src/vr_two_hand_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
float Dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
bool Near(float a, float b, float tol) { return std::fabs(a - b) <= tol; }
bool Orthonormal(const float m[3][3]) {
  bool ok = true;
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) ok = ok && Near(Dot(m[i], m[j]), i == j ? 1.0f : 0.0f, 1e-4f);
  return ok;
}
// the gun level, barrel along world +x: right = -y... keep it simple: right +y, back -x, up +z
void Level(float ax[3][3]) {
  const float a[3][3] = {{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) ax[i][j] = a[i][j];
}
}  // namespace

int main() {
  const dktwo::Settings s;
  float ax[3][3], out[3][3];
  const float r[3] = {0, 0, 0};

  std::printf("which guns are long\n");
  Check(dktwo::LongKind(dktwo::kVtShotGun, false) && dktwo::LongKind(dktwo::kVtRifle, false) &&
        dktwo::LongKind(dktwo::kVtShotGunPit, false) && dktwo::LongKind(dktwo::kVtMiniGun, false), "shotguns, rifles, the minigun: long");
  Check(!dktwo::LongKind(dktwo::kVtGun, false), "CRPG_Object_Gun (the pistols): not long");
  Check(dktwo::LongKind(dktwo::kVtGun, true), "... unless the test switch says so");
  Check(!dktwo::LongKind(0u, true) && !dktwo::LongKind(0x8206BE48u, true), "nothing held, or another weapon: not long");

  std::printf("the aim\n");
  Level(ax);
  float l[3] = {20, 0, 0};                      // the left hand straight ahead along the barrel
  Check(dktwo::Aim(r, ax, l, s, out), "hands 20 apart: two-handed");
  bool same = true;
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) same = same && Near(out[i][j], ax[i][j], 1e-5f);
  Check(same, "the left hand already on the barrel line: the gun does not turn");
  float l2[3] = {20, 0, 5};                     // the left hand raised: the muzzle comes up
  dktwo::Aim(r, ax, l2, s, out);
  const float want = 5.0f / std::sqrt(425.0f);
  Check(Near(-out[dktwo::kBack][2], want, 1e-4f) && Near(-out[dktwo::kBack][0], 20.0f / std::sqrt(425.0f), 1e-4f),
        "the left hand raised: the barrel points at it");
  Check(Orthonormal(out), "the turned axes are still square and unit");
  Check(Near(out[dktwo::kRight][0], 0.0f, 1e-4f) && Near(out[dktwo::kRight][1], 1.0f, 1e-4f), "a pitch only: the gun's right stays (no roll added)");
  float l3[3] = {20, -6, 0};                    // the left hand to the gun's left (-y = left here)
  dktwo::Aim(r, ax, l3, s, out);
  Check(-out[dktwo::kBack][1] < -0.2f, "the left hand to one side: the muzzle swings to it");
  // the right controller canted 30 degrees about the barrel: the cant stays
  float c = std::cos(0.5236f), sn = std::sin(0.5236f);
  float ac[3][3] = {{0, c, sn}, {-1, 0, 0}, {0, -sn, c}};
  dktwo::Aim(r, ac, l2, s, out);
  Check(Near(Dot(out[dktwo::kRight], ac[dktwo::kRight]), 1.0f, 0.03f) && Orthonormal(out), "a canted right hand keeps its cant");
  float lnear[3] = {4, 0, 0};
  Check(!dktwo::Aim(r, ax, lnear, s, out), "hands 4 apart (a pistol grip): no two-hand aim");
  float lback[3] = {-20, 0, 0};
  Check(dktwo::Aim(r, ax, lback, s, out) && Near(-out[dktwo::kBack][0], -1.0f, 1e-4f) && Orthonormal(out),
        "the left hand behind: turned all the way, still square (no blow-up)");

  std::printf("where the left hand sits on a long gun\n");
  Level(ax);
  const float grip[3] = {-0.02f, -2.57f, -1.76f};
  float spot[3];
  float lf[3] = {15, 0, -1};                   // 15 ahead
  dktwo::LongGripSpot(r, ax, lf, grip, s, spot);
  Check(Near(spot[dktwo::kBack], -15.0f, 1e-4f), "the spot follows the left hand along the barrel (15 ahead = back -15)");
  Check(Near(spot[dktwo::kRight], grip[0], 1e-6f) && Near(spot[dktwo::kUp], grip[2], 1e-6f), "at the pistol grip spot's side and height");
  float lfar[3] = {60, 0, 0};
  dktwo::LongGripSpot(r, ax, lfar, grip, s, spot);
  Check(Near(spot[dktwo::kBack], s.back_min, 1e-4f), "too far ahead: held at the front end");
  float lclose[3] = {1, 0, 0};
  dktwo::LongGripSpot(r, ax, lclose, grip, s, spot);
  Check(Near(spot[dktwo::kBack], s.back_max, 1e-4f), "too near: held at the back end of the fore-end");

  std::printf("PASSES=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
