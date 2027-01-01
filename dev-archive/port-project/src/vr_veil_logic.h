// The Darkness VR: the dark frame that stands in for the game's own screen effect while the Darkness speaks
// (2027-01-01, DRK-105). Pure logic, no SDK: the picture and its fade. tests/veil/.
//
// Tefa 2027-01-01: "when the Darkness speaks and the screen changes the effects, the framerate dropped significantly.
// is there a way to turn off these effects and just dim the whole picture with Vignette at the corners, maybe stylized
// vignette with barbed tentacles moving at the side of view or something custom that doesn't attack frame rate?"
//
// THE PICTURE is drawn once on the processor (no picture file): a light dimming of everything, darker toward the rim,
// and a ring of barbed tentacles that curl along the rim. It never changes while it is shown at full strength, so it
// costs no upload; it MOVES by its pose alone (a slow roll and a slow breath, vr_voice_fx.cpp). Only the fade in and
// out draws it again, at a few strengths (kLevels), a handful of uploads per speech.
#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

namespace dkveil {

constexpr int kLevels = 8;             // strengths the fade steps through (0 = hidden, kLevels = full)
constexpr float kPi = 3.14159265f;

struct Look {
  float dim = 0.22f;        // how dark the middle gets at full strength (0 = untouched, 1 = black)
  float rim = 0.92f;        // how dark the rim gets
  float hole = 0.42f;       // the rim's darkening starts here (share of half the picture)
  float solid = 0.80f;      // and is complete here; beyond it everything is `rim`
  int tentacles = 14;       // how many round the ring (0 = a plain vignette)
  float reach = 0.30f;      // how far the longest ones come in from `solid`, share of half the picture
  float thick = 0.030f;     // a tentacle's width at its root, share of half the picture
  uint32_t seed = 7u;
};

// The fade: the game's own amount (0..1, it rises while the Darkness speaks and falls after) made a level.
inline int LevelFor(float amount) {
  if (!(amount > 0.001f)) return 0;
  const int l = static_cast<int>(amount * kLevels + 0.999f);
  return l < 1 ? 1 : l > kLevels ? kLevels : l;
}

// While it fades in the frame comes in from outside the view: the picture is drawn larger and shrinks into place.
inline float ScaleFor(float amount, float from) {
  const float a = amount < 0.0f ? 0.0f : amount > 1.0f ? 1.0f : amount;
  const float e = 1.0f - (1.0f - a) * (1.0f - a);   // fast at first, settling
  return from + (1.0f - from) * e;
}

// The frame's own strength, moved toward shown (up) or hidden over in_s / out_s seconds. The game's amount follows
// the voice's loudness and drops to nothing between words [measured 2027-01-01], so the frame does not follow it:
// it comes in once, stays for the speech, and goes once.
inline float Ease(float shown, bool up, float dt, float in_s, float out_s) {
  const float step = dt / ((up ? in_s : out_s) > 0.01f ? (up ? in_s : out_s) : 0.01f);
  const float v = up ? shown + step : shown - step;
  return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
}

namespace detail {
inline float Clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
inline float Smooth(float a, float b, float x) {
  const float t = Clamp01((x - a) / (b - a));
  return t * t * (3.0f - 2.0f * t);
}
inline uint32_t Next(uint32_t* s) {
  *s = *s * 1664525u + 1013904223u;
  return *s >> 8;
}
inline float Rand(uint32_t* s) { return static_cast<float>(Next(s) & 0xFFFFu) / 65535.0f; }

// A soft disc of darkness into the coverage picture (the largest value wins, so strokes do not add up to bands).
inline void Dab(std::vector<float>* cov, int side, float cx, float cy, float r) {
  const float soft = 1.5f;
  const int x0 = static_cast<int>(cx - r - soft), x1 = static_cast<int>(cx + r + soft) + 1;
  const int y0 = static_cast<int>(cy - r - soft), y1 = static_cast<int>(cy + r + soft) + 1;
  for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < side; ++y) {
    for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < side; ++x) {
      const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
      const float c = Clamp01((r + soft * 0.5f - std::sqrt(dx * dx + dy * dy)) / soft);
      float& p = (*cov)[static_cast<size_t>(y) * side + x];
      if (c > p) p = c;
    }
  }
}

// A straight stroke from a to b, its width going from r0 to r1.
inline void Stroke(std::vector<float>* cov, int side, float ax, float ay, float bx, float by, float r0, float r1) {
  const float len = std::sqrt((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
  const int n = static_cast<int>(len * 2.0f) + 1;
  for (int i = 0; i <= n; ++i) {
    const float t = static_cast<float>(i) / n;
    Dab(cov, side, ax + (bx - ax) * t, ay + (by - ay) * t, r0 + (r1 - r0) * t);
  }
}
}  // namespace detail

// The tentacles alone: coverage 0..1 per pixel, side x side. Each one leaves the solid rim, curls along it while it
// comes inward and thins to a point, with barbs (short thorns) on alternating sides.
inline void DrawTentacles(const Look& look, int side, std::vector<float>* cov) {
  using namespace detail;
  cov->assign(static_cast<size_t>(side) * side, 0.0f);
  const float half = side * 0.5f;
  uint32_t seed = look.seed * 2654435761u + 12345u;
  for (int i = 0; i < look.tentacles; ++i) {
    const float a0 = (static_cast<float>(i) + 0.15f + 0.7f * Rand(&seed)) / look.tentacles * 2.0f * kPi;
    const float dir = (Next(&seed) & 1u) ? 1.0f : -1.0f;
    const float sweep = dir * (0.35f + 0.55f * Rand(&seed));             // how far round it curls, radians
    const float depth = look.reach * (0.45f + 0.55f * Rand(&seed));      // how far in it comes
    const float wave = 0.018f + 0.022f * Rand(&seed), waves = 2.0f + 2.0f * Rand(&seed);
    const float thick = look.thick * (0.7f + 0.6f * Rand(&seed)) * half;
    const int steps = 96;
    float px = 0.0f, py = 0.0f;
    for (int k = 0; k <= steps; ++k) {
      const float t = static_cast<float>(k) / steps;
      const float ang = a0 + sweep * t;
      const float rad = (look.solid + 0.04f - depth * std::pow(t, 0.8f) + wave * std::sin(waves * kPi * t)) * half;
      const float x = half + rad * std::cos(ang), y = half + rad * std::sin(ang);
      const float r = thick * (1.0f - t) * (1.0f - t) + 0.6f;
      if (k > 0) Stroke(cov, side, px, py, x, y, r, r);
      if (k > 6 && k < steps - 8 && (k % 9) == 0) {   // a barb: a thorn off the side, leaning back toward the root
        const float tx = x - px, ty = y - py;
        const float tl = std::sqrt(tx * tx + ty * ty) + 1e-6f;
        const float sgn = ((k / 9) & 1) ? 1.0f : -1.0f;
        const float nx = -ty / tl * sgn, ny = tx / tl * sgn;
        const float len = r * 2.6f + 2.0f;
        Stroke(cov, side, x, y, x + (nx - 0.6f * tx / tl) * len, y + (ny - 0.6f * ty / tl) * len, r * 0.55f, 0.2f);
      }
      px = x;
      py = y;
    }
  }
}

// The whole picture at one strength (level 1..kLevels): RGBA, 8 bits, alpha premultiplied, near-black with a
// trace of violet. `cov` = DrawTentacles' result for the same side.
inline void DrawVeil(const Look& look, int side, const std::vector<float>& cov, int level, std::vector<uint8_t>* px) {
  using namespace detail;
  px->assign(static_cast<size_t>(side) * side * 4, 0);
  const float strength = static_cast<float>(level < 0 ? 0 : level > kLevels ? kLevels : level) / kLevels;
  const float half = side * 0.5f;
  constexpr float kR = 0.020f, kG = 0.0f, kB = 0.035f;   // the darkness' own tint, barely there
  for (int y = 0; y < side; ++y) {
    for (int x = 0; x < side; ++x) {
      const float dx = (x + 0.5f - half) / half, dy = (y + 0.5f - half) / half;
      const float r = std::sqrt(dx * dx + dy * dy);
      float a = look.dim + (look.rim - look.dim) * Smooth(look.hole, look.solid, r);
      const float c = cov[static_cast<size_t>(y) * side + x];
      a = a + (0.97f - a) * c;
      a = Clamp01(a * strength);
      uint8_t* p = px->data() + (static_cast<size_t>(y) * side + x) * 4;
      p[0] = static_cast<uint8_t>(kR * a * 255.0f + 0.5f);
      p[1] = static_cast<uint8_t>(kG * a * 255.0f + 0.5f);
      p[2] = static_cast<uint8_t>(kB * a * 255.0f + 0.5f);
      p[3] = static_cast<uint8_t>(a * 255.0f + 0.5f);
    }
  }
}

// Where and how large the picture hangs in front of the eyes (OpenXR VIEW space): `tangent` is how far the
// picture's edge lies from straight ahead (tan of the angle; 1.8 = about 61 degrees), `scale` from ScaleFor,
// `roll_deg` the slow roll. pose = position xyz, orientation xyzw.
inline void Place(float dist_m, float tangent, float scale, float roll_deg, float pose[7], float* side_m) {
  const float h = roll_deg * kPi / 360.0f;
  pose[0] = 0.0f;
  pose[1] = 0.0f;
  pose[2] = -dist_m;
  pose[3] = 0.0f;
  pose[4] = 0.0f;
  pose[5] = std::sin(h);
  pose[6] = std::cos(h);
  *side_m = 2.0f * dist_m * tangent * scale;
}

}  // namespace dkveil
