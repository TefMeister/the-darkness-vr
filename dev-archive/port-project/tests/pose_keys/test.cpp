// Tests for vr_pose_keys_logic.cpp (2026-12-22, DRK-039, the fingers per key of a move). See README.txt.
#include <cmath>
#include <cstdio>

#include "../../src/vr_pose_keys_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
constexpr float kRad = 3.14159265f / 180.0f;
std::array<float, 3> Deg(float x, float y, float z) { return {x * kRad, y * kRad, z * kRad}; }

// Ground truth built on its own: the 3x3 of R = Rz Ry Rx, as vr_hand_poser_link.cpp's EulerToRows writes r[][].
void Matrix(const std::array<float, 3>& e, float r[3][3]) {
  const float cx = std::cos(e[0]), sx = std::sin(e[0]), cy = std::cos(e[1]), sy = std::sin(e[1]), cz = std::cos(e[2]), sz = std::sin(e[2]);
  const float m[3][3] = {{cy * cz, sx * sy * cz - cx * sz, cx * sy * cz + sx * sz},
                         {cy * sz, sx * sy * sz + cx * cz, cx * sy * sz - sx * cz},
                         {-sy, sx * cy, cx * cy}};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) r[i][j] = m[i][j];
}
// the degrees between two turns given as angles
float Apart(const std::array<float, 3>& a, const std::array<float, 3>& b) {
  float ra[3][3], rb[3][3];
  Matrix(a, ra);
  Matrix(b, rb);
  float trace = 0.0f;   // trace(Ra^T Rb)
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) trace += ra[i][j] * rb[i][j];
  float c = (trace - 1.0f) * 0.5f;
  c = c > 1.0f ? 1.0f : (c < -1.0f ? -1.0f : c);
  return std::acos(c) / kRad;
}
bool Same(const std::array<float, 3>& a, const std::array<float, 3>& b, float tol_deg = 0.05f) { return Apart(a, b) <= tol_deg; }
// a quaternion's own 3x3 (the textbook form), against Matrix
float QuatOff(const std::array<float, 3>& e) {
  float q[4], r[3][3];
  dkpk::QuatOf(e, q);
  Matrix(e, r);
  const float x = q[0], y = q[1], z = q[2], w = q[3];
  const float m[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)},
                         {2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)},
                         {2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)}};
  float worst = 0.0f;
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) worst = std::fmax(worst, std::fabs(m[i][j] - r[i][j]));
  return worst;
}

constexpr int kA = 38, kB = 39, kC = 40;   // three bones
}  // namespace

int main() {
  using dkpk::Blend;
  using dkpk::Joints;
  using dkpk::KeyPose;

  std::printf("the angle order\n");
  Check(QuatOff(Deg(30, 0, 0)) < 1e-5f && QuatOff(Deg(0, 40, 0)) < 1e-5f && QuatOff(Deg(0, 0, 50)) < 1e-5f, "one angle at a time: the quaternion is the writer's matrix");
  Check(QuatOff(Deg(25, -40, 70)) < 1e-5f && QuatOff(Deg(-110, 15, 160)) < 1e-5f, "three angles together: the quaternion is the writer's matrix (Rz Ry Rx)");
  {
    float q[4];
    dkpk::QuatOf(Deg(25, -40, 70), q);
    const auto back = dkpk::EulerOf(q);
    Check(Same(back, Deg(25, -40, 70), 0.01f) && std::fabs(back[0] - 25 * kRad) < 1e-4f, "angles -> quaternion -> the same angles");
  }

  std::vector<KeyPose> keys(3);
  keys[0].at = 0;
  keys[0].joints = {{kA, Deg(0, 0, 0)}, {kB, Deg(10, 0, 0)}};
  keys[1].at = 30;
  keys[1].joints = {{kA, Deg(0, 0, 60)}, {kB, Deg(10, 0, 0)}, {kC, Deg(0, 20, 0)}};
  keys[2].at = 60;
  keys[2].joints = {{kA, Deg(0, 0, 90)}, {kB, Deg(50, 0, 0)}};

  std::printf("the ends and the middle\n");
  Joints out;
  int lo = -1, hi = -1;
  float k = -1.0f;
  Check(Blend(keys, 0.0f, &out, &lo, &hi, &k) && lo == 0 && hi == 0 && k == 0.0f && Same(out[kA], Deg(0, 0, 0)) && Same(out[kB], Deg(10, 0, 0)), "frame 0: the spot's own file");
  out.clear();
  Check(Blend(keys, 60.0f, &out, &lo, &hi, &k) && lo == 60 && hi == 60 && Same(out[kA], Deg(0, 0, 90)) && Same(out[kB], Deg(50, 0, 0)), "the last frame: the last key's file");
  out.clear();
  Check(Blend(keys, 30.0f, &out, &lo, &hi, &k) && lo == 30 && hi == 30 && Same(out[kA], Deg(0, 0, 60)), "on a key: that key's file alone");
  out.clear();
  Check(Blend(keys, 15.0f, &out, &lo, &hi, &k) && lo == 0 && hi == 30 && std::fabs(k - 0.5f) < 1e-6f && Same(out[kA], Deg(0, 0, 30)), "frame 15: half way between the keys at 0 and 30");
  out.clear();
  Check(Blend(keys, 40.0f, &out, &lo, &hi, &k) && lo == 30 && hi == 60 && std::fabs(k - 1.0f / 3.0f) < 1e-6f && Same(out[kA], Deg(0, 0, 70)) && Same(out[kB], Deg(10 + 40.0f / 3.0f, 0, 0), 0.05f),
        "frame 40: a third of the way from the key at 30 to the key at 60");
  out.clear();
  Check(Blend(keys, 99.0f, &out, &lo, &hi, &k) && lo == 60 && hi == 60 && Same(out[kA], Deg(0, 0, 90)), "past the last key: it stays on the last");

  std::printf("files that are not there\n");
  out.clear();
  Check(Blend(keys, 15.0f, &out, &lo, &hi, &k) && out.count(kC) == 1 && Same(out[kC], Deg(0, 20, 0)), "a joint in only the upper file: taken from it whole");
  out.clear();
  Check(Blend(keys, 45.0f, &out, &lo, &hi, &k) && out.count(kC) == 1 && Same(out[kC], Deg(0, 20, 0)), "a joint in only the lower file: taken from it whole");
  {
    std::vector<KeyPose> two = {keys[0], keys[2]};   // the key at 30 has no pose file: it is not in the list
    out.clear();
    Check(Blend(two, 30.0f, &out, &lo, &hi, &k) && lo == 0 && hi == 60 && std::fabs(k - 0.5f) < 1e-6f && Same(out[kA], Deg(0, 0, 45)) && out.count(kC) == 0,
          "a key with no pose file is skipped: frame 30 blends the keys at 0 and 60");
    std::vector<KeyPose> no_zero = {keys[1], keys[2]};   // the spot has no file of its own
    out.clear();
    Check(Blend(no_zero, 10.0f, &out, &lo, &hi, &k) && lo == 30 && hi == 30 && k == 0.0f && Same(out[kA], Deg(0, 0, 60)), "no file for frame 0: below the first posed key, that key alone");
    std::vector<KeyPose> none;
    out = {{kA, Deg(1, 2, 3)}};
    Check(!Blend(none, 10.0f, &out, &lo, &hi, &k) && out.size() == 1, "no posed key at all: nothing is given and nothing is touched");
    std::vector<KeyPose> blank = {KeyPose{}};
    Check(!Blend(blank, 0.0f, &out, &lo, &hi, &k), "a key with no joints counts as no key");
  }

  std::printf("turns, not angles\n");
  {
    // (x, y, z) and (x + 180, 180 - y, z + 180) are the same turn written twice
    const auto one = Deg(20, 30, 40), twin = Deg(200, 150, 220);
    Check(Same(one, twin, 0.01f), "the two triples really are one turn (the test's own matrix)");
    std::vector<KeyPose> same(2);
    same[0].at = 0;
    same[0].joints = {{kA, one}};
    same[1].at = 60;
    same[1].joints = {{kA, twin}};
    bool still = true;
    for (float f : {10.0f, 30.0f, 50.0f}) {
      out.clear();
      Blend(same, f, &out, &lo, &hi, &k);
      still = still && Same(out[kA], one, 0.05f);
    }
    Check(still, "between two triples of the same turn the joint does not move (angle by angle it would swing 180 degrees)");
    std::vector<KeyPose> wrap(2);
    wrap[0].at = 0;
    wrap[0].joints = {{kA, Deg(0, 0, 170)}};
    wrap[1].at = 60;
    wrap[1].joints = {{kA, Deg(0, 0, -170)}};
    out.clear();
    Blend(wrap, 30.0f, &out, &lo, &hi, &k);
    Check(Same(out[kA], Deg(0, 0, 180), 0.05f), "170 to -170 degrees goes the short way: the middle is 180, not 0");
    out.clear();
    Blend(wrap, 15.0f, &out, &lo, &hi, &k);
    Check(Same(out[kA], Deg(0, 0, 175), 0.05f), "... and a quarter of the way is 175");
    // a blend about a slanted line: the middle is the same angle from both ends, and half of the whole
    std::vector<KeyPose> slant(2);
    slant[0].at = 0;
    slant[0].joints = {{kA, Deg(10, 20, 30)}};
    slant[1].at = 60;
    slant[1].joints = {{kA, Deg(-40, 50, 100)}};
    out.clear();
    Blend(slant, 30.0f, &out, &lo, &hi, &k);
    const float whole = Apart(slant[0].joints[kA], slant[1].joints[kA]);
    Check(std::fabs(Apart(out[kA], slant[0].joints[kA]) - whole / 2) < 0.05f && std::fabs(Apart(out[kA], slant[1].joints[kA]) - whole / 2) < 0.05f,
          "three angles changing together: the middle is half the turn from each end");
  }

  std::printf("the ease under a moving target\n");
  {
    constexpr float kEase = 0.12f, kSolve = 1.0f / 90.0f;
    // the old rule (a changed target always restarts): the target moves every solve for a second
    dkpk::Ease old_rule;
    old_rule.shown = old_rule.from = old_rule.to = Deg(0, 0, 0);
    dkpk::Ease e = old_rule;
    float now = 10.0f;
    for (int i = 1; i <= 90; ++i, now += kSolve) {
      const auto target = Deg(0, 0, static_cast<float>(i));
      dkpk::EaseStep(&old_rule, target, now, kEase, false);
      dkpk::EaseStep(&e, target, now, kEase, true);
    }
    Check(std::fabs(old_rule.shown[2]) < 0.01f * kRad, "restarted at every change, the joint stands still while the target moves 90 degrees (the fault the plan warned of)");
    Check(std::fabs(e.shown[2] - 90 * kRad) < 1e-4f, "inside one move the joint is on the target at every solve");
    // entering a move eases, then follows
    dkpk::Ease in;
    in.shown = in.from = in.to = Deg(0, 0, 0);
    now = 20.0f;
    dkpk::EaseStep(&in, Deg(0, 0, 40), now, kEase, false);
    Check(std::fabs(in.shown[2]) < 1e-5f, "a new pose starts from what is shown");
    dkpk::EaseStep(&in, Deg(0, 0, 42), now + kEase / 2, kEase, true);
    Check(std::fabs(in.shown[2] - 21 * kRad) < 1e-4f, "half way through the ease, with the target moved inside the move: half way to the NEW target");
    dkpk::EaseStep(&in, Deg(0, 0, 44), now + kEase, kEase, true);
    Check(std::fabs(in.shown[2] - 44 * kRad) < 1e-5f, "the ease over: on the target");
    // leaving the move eases again
    dkpk::EaseStep(&in, Deg(0, 0, 0), now + 1.0f, kEase, false);
    Check(std::fabs(in.shown[2] - 44 * kRad) < 1e-5f, "leaving the move: from what is shown, not a jump");
    dkpk::EaseStep(&in, Deg(0, 0, 0), now + 1.0f + kEase, kEase, false);
    Check(std::fabs(in.shown[2]) < 1e-5f, "... and there 0.12 s later");
    dkpk::EaseStep(&in, Deg(0, 0, 0), now + 5.0f, kEase, false);
    Check(std::fabs(in.shown[2]) < 1e-5f, "an unchanged target stays put");
  }

  std::printf("PASSES=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
