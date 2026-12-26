// Number test of dk_eye_clip.h. Build and run:
//   clang++ -std=c++20 -O2 dk_eye_clip_test.cpp -o dk_eye_clip_test.exe && dk_eye_clip_test.exe
// Proves, with numbers only: one matrix per eye turns the game's finished positions into the eye's,
// for eyes apart, eyes turned outward and lopsided fields of view; that it still holds in the 32-bit
// floats a shader works in, to a small part of a pixel; and what happens to a sky drawn "at the far
// plane" (it lands at infinity: no shift between the eyes, which is right).
#include "dk_eye_clip.h"

#include <cstdint>
#include <cstdio>

using namespace dkeye;

static int g_checks = 0, g_failed = 0;
#define CHECK(what)                                       \
  do {                                                    \
    ++g_checks;                                           \
    if (!(what)) {                                        \
      ++g_failed;                                         \
      std::printf("FAIL line %d: %s\n", __LINE__, #what); \
    }                                                     \
  } while (0)

struct V4 {
  double v[4];
};
static V4 Apply(const Mat4& m, const V4& p) {
  V4 r = {};
  for (int i = 0; i < 4; ++i)
    for (int k = 0; k < 4; ++k) r.v[i] += m.m[i][k] * p.v[k];
  return r;
}
static void ApplyFloat(const Mat4& m, const float p[4], float out[4]) {
  for (int i = 0; i < 4; ++i) {
    float sum = 0.0f;
    for (int k = 0; k < 4; ++k) sum += float(m.m[i][k]) * p[k];
    out[i] = sum;
  }
}
static Mat4 Translate(double x, double y, double z) {
  Mat4 r = Identity();
  r.m[0][3] = x;
  r.m[1][3] = y;
  r.m[2][3] = z;
  return r;
}
static Mat4 TurnY(double radians) {
  Mat4 r = Identity();
  r.m[0][0] = std::cos(radians);
  r.m[0][2] = std::sin(radians);
  r.m[2][0] = -std::sin(radians);
  r.m[2][2] = std::cos(radians);
  return r;
}
static uint64_t g_seed = 0x9E3779B97F4A7C15ull;
static double Rand(double lo, double hi) {
  g_seed ^= g_seed << 13;
  g_seed ^= g_seed >> 7;
  g_seed ^= g_seed << 17;
  return lo + (hi - lo) * double(g_seed >> 11) / double(1ull << 53);
}

// The largest distance on screen, in pixels of a `width` wide eye picture, between M * clip_game and
// the eye's own projection, over random points in front of the game's camera.
static double WorstPixels(const Mat4& proj_game, const Mat4& view_game, const Mat4& proj_eye,
                          const Mat4& view_eye, bool in_float, double width, double far_limit) {
  Mat4 m;
  if (!EyeFromGame(proj_game, view_game, proj_eye, view_eye, &m)) return 1e30;
  Mat4 view_inverse;
  Inverse(view_game, &view_inverse);
  double worst = 0.0;
  for (int i = 0; i < 20000; ++i) {
    double z = Rand(0.2, far_limit);
    V4 in_camera = {{Rand(-1.2, 1.2) * z, Rand(-1.0, 1.0) * z, z, 1.0}};
    V4 world = Apply(view_inverse, in_camera);
    V4 clip_game = Apply(Mul(proj_game, view_game), world);
    V4 truth = Apply(Mul(proj_eye, view_eye), world);
    double got[4];
    if (in_float) {
      float in[4] = {float(clip_game.v[0]), float(clip_game.v[1]), float(clip_game.v[2]),
                     float(clip_game.v[3])};
      float out[4];
      ApplyFloat(m, in, out);
      for (int k = 0; k < 4; ++k) got[k] = out[k];
    } else {
      V4 out = Apply(m, clip_game);
      for (int k = 0; k < 4; ++k) got[k] = out.v[k];
    }
    if (truth.v[3] <= 0.05) continue;  // behind or at the eye
    double dx = (got[0] / got[3] - truth.v[0] / truth.v[3]) * width * 0.5;
    double dy = (got[1] / got[3] - truth.v[1] / truth.v[3]) * width * 0.5;
    double d = std::sqrt(dx * dx + dy * dy);
    if (d > worst) worst = d;
  }
  return worst;
}

int main() {
  // The game's camera: an even field of view wide enough to hold both eyes, the game's own depths.
  Mat4 proj_game = PerspectiveTangents(-1.3, 1.3, -1.1, 1.1, 0.1, 3000.0);
  Mat4 view_game = Mul(TurnY(0.7), Translate(-12.0, -1.7, 40.0));  // somewhere in a level

  // A headset eye: lopsided tangents (a Quest-like left eye), its own depths, 32 mm to the left.
  Mat4 proj_left = PerspectiveTangents(-1.376, 0.839, -1.428, 0.966, 0.05, 5000.0);
  Mat4 proj_right = PerspectiveTangents(-0.839, 1.376, -1.428, 0.966, 0.05, 5000.0);
  Mat4 view_left = Mul(Translate(0.032, 0.0, 0.0), view_game);
  Mat4 view_right = Mul(Translate(-0.032, 0.0, 0.0), view_game);

  // Exact in double precision.
  CHECK(WorstPixels(proj_game, view_game, proj_left, view_left, false, 2064, 2500) < 1e-6);
  CHECK(WorstPixels(proj_game, view_game, proj_right, view_right, false, 2064, 2500) < 1e-6);

  // Eyes turned outward 5 degrees each (a canted headset) and a little up and back: still exact.
  Mat4 view_canted = Mul(Mul(TurnY(-0.0873), Translate(0.034, -0.004, 0.006)), view_game);
  CHECK(WorstPixels(proj_game, view_game, proj_left, view_canted, false, 2064, 2500) < 1e-6);

  // In a shader's 32-bit floats: a small part of a pixel, near and far.
  double near_float = WorstPixels(proj_game, view_game, proj_left, view_left, true, 2064, 30);
  double far_float = WorstPixels(proj_game, view_game, proj_left, view_left, true, 2064, 2500);
  std::printf("32-bit floats, worst error: %.4f px within 30 m, %.4f px to 2500 m\n", near_float,
              far_float);
  CHECK(near_float < 0.05);
  CHECK(far_float < 0.05);

  // The relative form gives the same matrix.
  Mat4 a, b;
  CHECK(EyeFromGame(proj_game, view_game, proj_left, view_left, &a));
  CHECK(EyeFromGameRelative(proj_game, proj_left, Translate(0.032, 0.0, 0.0), &b));
  double apart = 0.0;
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j) apart = std::fmax(apart, std::fabs(a.m[i][j] - b.m[i][j]));
  CHECK(apart < 1e-9);

  // The same camera and projection for game and eye: M is the identity (a draw is left alone).
  Mat4 same;
  CHECK(EyeFromGame(proj_game, view_game, proj_game, view_game, &same));
  double off = 0.0;
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j)
      off = std::fmax(off, std::fabs(same.m[i][j] - (i == j ? 1.0 : 0.0)));
  CHECK(off < 1e-9);

  // A real point shifts between the eyes by its depth: near much, far little.
  Mat4 m_left, m_right;
  EyeFromGame(proj_game, view_game, proj_left, view_left, &m_left);
  EyeFromGame(proj_game, view_game, proj_left, view_right, &m_right);  // same lens, other place
  auto shift_at = [&](double z, double clip_z_override, bool use_override) {
    V4 clip = Apply(proj_game, V4{{0.0, 0.0, z, 1.0}});
    if (use_override) clip.v[2] = clip_z_override;
    V4 l = Apply(m_left, clip), r = Apply(m_right, clip);
    return (l.v[0] / l.v[3] - r.v[0] / r.v[3]) * 2064 * 0.5;
  };
  double shift_1m = shift_at(1.0, 0, false), shift_100m = shift_at(100.0, 0, false);
  std::printf("shift between the eyes: %.1f px at 1 m, %.2f px at 100 m\n", shift_1m, shift_100m);
  CHECK(shift_1m > 30.0 && shift_100m < 1.0 && shift_100m > 0.0);
  // A sky drawn close to the camera (w = 10) but forced onto the far plane (z = w): it must not
  // shift like a thing 10 m away. It comes out as far as the far plane.
  double shift_sky = shift_at(10.0, 10.0, true);
  std::printf("a sky forced to the far plane at w = 10: %.3f px (a real thing at 10 m: %.2f px)\n",
              shift_sky, shift_at(10.0, 0, false));
  CHECK(std::fabs(shift_sky) < 0.05);

  // A projection that cannot be undone is refused.
  Mat4 flat = proj_game;
  for (int j = 0; j < 4; ++j) flat.m[2][j] = 0.0;
  Mat4 none;
  CHECK(!EyeFromGame(flat, view_game, proj_left, view_left, &none));

  std::printf("%d checks, %d failed\n", g_checks, g_failed);
  return g_failed ? 1 : 0;
}
