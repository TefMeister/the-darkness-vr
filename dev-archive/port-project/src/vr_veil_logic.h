// The Darkness VR: the dark frame that stands in for the game's own screen effect while the Darkness speaks
// (2027-01-01, DRK-105). Pure logic, no SDK: the picture and its fade. tests/veil/.
//
// Tefa 2027-01-01: "when the Darkness speaks and the screen changes the effects, the framerate dropped significantly.
// is there a way to turn off these effects and just dim the whole picture with Vignette at the corners, maybe stylized
// vignette with barbed tentacles moving at the side of view or something custom that doesn't attack frame rate?"
// Tefa the same evening, on the first picture of it: "the edges of the vignette have to completely black so it is like a
// tunnel vision and the root of the barbed branches cannot be seen so they have to go all the way into the completely
// black edges. when Darkness starts to speak, it has to gradually close in, with barbed tentacles growing outwards slowly
// and when it stops speaking, it has to pull back quicky but smoothly and restore the brightness of the screen."
//
// THE PICTURE is made on the processor (no picture file): a light dimming of the middle, a rim that is completely black,
// and barbed tentacles that start inside the black and grow out of it toward the middle. The slow parts are worked out
// ONCE (Maps): for every pixel how dark the rim is there, how much of a tentacle covers it, and WHEN along its growth
// the tentacle reaches it. A stage of the growth is then one cheap pass over the pixels. At full growth nothing is
// drawn again: the frame moves by its pose alone (vr_voice_fx.cpp).
#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

namespace dkveil {

constexpr int kStages = 24;            // steps of the growth (0 = hidden, kStages = fully grown)
constexpr float kPi = 3.14159265f;

struct Look {
  float dim = 0.22f;        // how dark the middle gets when fully grown (0 = untouched, 1 = black)
  float hole = 0.40f;       // the rim's darkening starts here (share of half the picture)
  float solid = 0.74f;      // and is COMPLETELY black from here outward (the tunnel's wall)
  int tentacles = 14;       // how many round the ring (0 = a plain tunnel)
  float root = 0.12f;       // their roots lie this far inside the black, so no root is ever seen
  float reach = 0.40f;      // how far the longest ones come out of the black, share of half the picture
  float thick = 0.042f;     // a tentacle's width where it leaves the black, share of half the picture
  uint32_t seed = 7u;
};

struct Maps {
  int side = 0;
  std::vector<float> edge;  // 0 in the middle .. 1 where the rim is black
  std::vector<float> cov;   // how much of a tentacle covers the pixel, 0..1
  std::vector<float> when;  // the share of the growth at which it gets there, 0..1
};

// The frame's own strength, moved toward shown (up) or hidden over in_s / out_s seconds. The game's amount follows
// the voice's loudness and drops to nothing between words [measured 2027-01-01], so the frame does not follow it:
// it closes in once, stays for the speech, and pulls back once.
inline float Ease(float shown, bool up, float dt, float in_s, float out_s) {
  const float step = dt / ((up ? in_s : out_s) > 0.01f ? (up ? in_s : out_s) : 0.01f);
  const float v = up ? shown + step : shown - step;
  return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
}

// Smooth at both ends: no jerk when it starts to move and none when it arrives.
inline float Soft(float shown) {
  const float a = shown < 0.0f ? 0.0f : shown > 1.0f ? 1.0f : shown;
  return a * a * (3.0f - 2.0f * a);
}

inline int StageFor(float shown) {
  if (!(shown > 0.0005f)) return 0;
  const int s = static_cast<int>(Soft(shown) * kStages + 0.999f);
  return s < 1 ? 1 : s > kStages ? kStages : s;
}

// It closes in from outside the view: the picture is drawn `from` times larger and shrinks into place.
inline float ScaleFor(float shown, float from) { return from + (1.0f - from) * Soft(shown); }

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

// A soft disc of tentacle, reached at share `t` of the growth. The largest coverage and the earliest time win.
inline void Dab(Maps* m, float cx, float cy, float r, float t) {
  const float soft = 1.5f;
  const int side = m->side;
  const int x0 = static_cast<int>(cx - r - soft), x1 = static_cast<int>(cx + r + soft) + 1;
  const int y0 = static_cast<int>(cy - r - soft), y1 = static_cast<int>(cy + r + soft) + 1;
  for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < side; ++y) {
    for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < side; ++x) {
      const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
      const float c = Clamp01((r + soft * 0.5f - std::sqrt(dx * dx + dy * dy)) / soft);
      if (c <= 0.0f) continue;
      const size_t at = static_cast<size_t>(y) * side + x;
      if (c > m->cov[at]) m->cov[at] = c;
      if (t < m->when[at]) m->when[at] = t;
    }
  }
}

// A straight stroke from a to b, its width going from r0 to r1 and its time from t0 to t1.
inline void Stroke(Maps* m, float ax, float ay, float bx, float by, float r0, float r1, float t0, float t1) {
  const float len = std::sqrt((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
  const int n = static_cast<int>(len * 2.0f) + 1;
  for (int i = 0; i <= n; ++i) {
    const float k = static_cast<float>(i) / n;
    Dab(m, ax + (bx - ax) * k, ay + (by - ay) * k, r0 + (r1 - r0) * k, t0 + (t1 - t0) * k);
  }
}
}  // namespace detail

// The slow part, once: the rim, and every tentacle from its root inside the black to its tip, with barbs (short
// thorns) on alternating sides. The growth's time runs from the black's edge (0) to the tips (1); what lies inside the
// black has time 0 (it is black there anyway).
inline void MakeMaps(const Look& look, int side, Maps* m) {
  using namespace detail;
  m->side = side;
  const size_t n = static_cast<size_t>(side) * side;
  m->edge.assign(n, 0.0f);
  m->cov.assign(n, 0.0f);
  m->when.assign(n, 2.0f);
  const float half = side * 0.5f;
  for (int y = 0; y < side; ++y) {
    for (int x = 0; x < side; ++x) {
      const float dx = (x + 0.5f - half) / half, dy = (y + 0.5f - half) / half;
      m->edge[static_cast<size_t>(y) * side + x] = Smooth(look.hole, look.solid, std::sqrt(dx * dx + dy * dy));
    }
  }
  uint32_t seed = look.seed * 2654435761u + 12345u;
  for (int i = 0; i < look.tentacles; ++i) {
    const float a0 = (static_cast<float>(i) + 0.15f + 0.7f * Rand(&seed)) / look.tentacles * 2.0f * kPi;
    const float dir = (Next(&seed) & 1u) ? 1.0f : -1.0f;
    const float sweep = dir * (0.35f + 0.55f * Rand(&seed));             // how far round it curls, radians
    const float depth = look.reach * (0.45f + 0.55f * Rand(&seed));      // how far out of the black it comes
    const float wave = 0.018f + 0.022f * Rand(&seed), waves = 2.0f + 2.0f * Rand(&seed);
    const float thick = look.thick * (0.7f + 0.6f * Rand(&seed)) * half;
    const float all = look.root + depth;                                 // root to tip, along the radius
    const float t_out = look.root / all;                                 // where it leaves the black
    const int steps = 120;
    float px = 0.0f, py = 0.0f, pt = 0.0f;
    for (int k = 0; k <= steps; ++k) {
      const float t = static_cast<float>(k) / steps;
      const float ang = a0 + sweep * t;
      const float rad = (look.solid + look.root - all * std::pow(t, 0.85f) + wave * std::sin(waves * kPi * t) * t) * half;
      const float x = half + rad * std::cos(ang), y = half + rad * std::sin(ang);
      const float r = thick * (1.0f - t) * (1.0f - t) + 0.6f;
      const float grow = t <= t_out ? 0.0f : (t - t_out) / (1.0f - t_out);   // the growth's time at this point
      if (k > 0) Stroke(m, px, py, x, y, r, r, pt, grow);
      if (k > 6 && k < steps - 8 && (k % 9) == 0) {   // a barb: a thorn off the side, leaning back toward the root
        const float tx = x - px, ty = y - py;
        const float tl = std::sqrt(tx * tx + ty * ty) + 1e-6f;
        const float sgn = ((k / 9) & 1) ? 1.0f : -1.0f;
        const float nx = -ty / tl * sgn, ny = tx / tl * sgn;
        const float len = r * 2.6f + 2.0f;
        const float late = grow + 0.08f > 1.0f ? 1.0f : grow + 0.08f;      // a thorn comes out just after its stem
        Stroke(m, x, y, x + (nx - 0.6f * tx / tl) * len, y + (ny - 0.6f * ty / tl) * len, r * 0.55f, 0.2f, grow, late);
      }
      px = x;
      py = y;
      pt = grow;
    }
  }
}

// One stage of the growth (1..kStages): RGBA, 8 bits, alpha premultiplied. The rim is black at every stage (it is the
// pose that brings it into view); the middle's dimming and the tentacles' length grow with the stage.
inline void DrawStage(const Look& look, const Maps& m, int stage, std::vector<uint8_t>* px) {
  using namespace detail;
  const size_t n = static_cast<size_t>(m.side) * m.side;
  px->assign(n * 4, 0);
  const float grown = static_cast<float>(stage < 0 ? 0 : stage > kStages ? kStages : stage) / kStages;
  const float dim = look.dim * grown;
  constexpr float kTipSoft = 0.06f;      // the growing tip fades over this share of the growth
  for (size_t i = 0; i < n; ++i) {
    float a = dim + (1.0f - dim) * m.edge[i];
    const float c = m.cov[i];
    if (c > 0.0f) {
      const float there = Clamp01((grown - m.when[i]) / kTipSoft + 1.0f);   // reached = all there; just ahead = fading in
      a = a + (1.0f - a) * c * there;
    }
    (*px)[i * 4 + 3] = static_cast<uint8_t>(Clamp01(a) * 255.0f + 0.5f);   // colour stays 0: pure black
  }
}

// Where and how large the picture hangs in front of the eyes (OpenXR VIEW space): `tangent` is how far the
// picture's edge lies from straight ahead (tan of the angle), `scale` from ScaleFor, `roll_deg` the slow roll.
// pose = position xyz, orientation xyzw.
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
