// Tests for vr_wheel_logic.cpp (2026-12-01, DRK-021). See README.txt.
#include <cmath>
#include <cstdio>

#include "../../src/vr_wheel_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
constexpr uint32_t Y = 0x8000u, LS = 0x0040u, RS = 0x0080u, B = 0x2000u;

// A pose from a yaw (degrees, + = left, OpenXR turns about +Y) and a pitch (degrees, + = up).
void Turn(float yaw_deg, float pitch_deg, float q[4]) {
  const float y = yaw_deg * 3.14159265f / 360.0f, p = pitch_deg * 3.14159265f / 360.0f;
  const float cy = std::cos(y), sy = std::sin(y), cp = std::cos(p), sp = std::sin(p);
  q[0] = cy * sp; q[1] = sy * cp; q[2] = -sy * sp; q[3] = cy * cp;
}
// A controller at `pos` pointing at the point `at`.
void PointAt(const float pos[3], const float at[3], float aim[7]) {
  const float d[3] = {at[0] - pos[0], at[1] - pos[1], at[2] - pos[2]};
  const float len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  const float yaw = std::atan2(-d[0], -d[2]) * 57.29578f, pitch = std::asin(d[1] / len) * 57.29578f;
  aim[0] = pos[0]; aim[1] = pos[1]; aim[2] = pos[2];
  Turn(yaw, pitch, aim + 3);
}
}  // namespace

int main() {
  using namespace dkwheel;
  Settings s;
  std::printf("opening and closing\n");
  {   // as shipped since 2026-12-28 (DRK-085): the stick clicks open nothing
    Opener o;
    Check(o.Step({RS, 0, true}, s).open == kClosed && o.Step({RS, 2000, true}, s).open == kClosed, "right stick clicked in and held: no wheel");
    Check(o.Step({LS, 2010, true}, s).open == kClosed, "left stick clicked in: no wheel");
    o.Step({0, 2020, true}, s);
    o.Step({B, 2030, true}, s);
    Check(o.Step({B | RS, 2290, true}, s).opened == kRightGuns, "B held still opens the right gun wheel, a stick clicked meanwhile or not");
    Check(o.Step({RS, 2300, true}, s).closed == kRightGuns, "B let go: it closes with the pick, the stick does not keep it");
  }
  s.stick_click = 1;   // the old way in, still there behind its setting: all below
  {
    Opener o;
    OpenOut r = o.Step({RS, 0, true}, s);
    Check(r.opened == kRightGuns && r.open == kRightGuns, "right stick clicked in: the right gun wheel opens at once");
    r = o.Step({RS | LS, 10, true}, s);
    Check(r.open == kRightGuns && r.opened == kClosed, "the left stick clicked too: still the right wheel (one at a time)");
    r = o.Step({LS, 20, true}, s);
    Check(r.closed == kRightGuns && r.open == kClosed, "right stick let go: it closes and asks for the pick");
    r = o.Step({0, 30, true}, s);
    Check(r.opened == kClosed && r.closed == kClosed, "the left stick let go after: nothing opens or closes");
    r = o.Step({LS, 40, true}, s);
    Check(r.opened == kLeftGuns, "left stick clicked in: the left gun wheel");
    r = o.Step({0, 50, true}, s);
    Check(r.closed == kLeftGuns, "and let go: it closes with a pick");
  }
  {
    Opener o;
    OpenOut r = o.Step({Y, 0, true}, s);
    Check(r.open == kClosed, "Y pressed: no wheel yet");
    r = o.Step({Y, 299, true}, s);
    Check(r.open == kClosed, "Y held 0.299 s: still none (a quick Y is the Darkness out / in)");
    r = o.Step({Y, 300, true}, s);
    Check(r.opened == kPowers, "Y held 0.3 s: the powers wheel");
    r = o.Step({0, 900, true}, s);
    Check(r.closed == kPowers, "Y let go: it closes with a pick");
    o.Step({Y, 1000, true}, s);
    r = o.Step({0, 1100, true}, s);
    Check(r.opened == kClosed && r.closed == kClosed, "a quick Y tap opens nothing");
  }
  {   // 2026-12-25 (DRK-046, Tefa: "aim with the controller and let go of B to pick it")
    Opener o;
    OpenOut r = o.Step({B, 0, true}, s);
    Check(r.open == kClosed, "B pressed: no wheel yet");
    r = o.Step({B, 249, true}, s);
    Check(r.open == kClosed, "B held 0.249 s: still none (a quick B keeps its job)");
    r = o.Step({B, 250, true}, s);
    Check(r.opened == kRightGuns, "B held 0.25 s: the right gun wheel");
    r = o.Step({B, 900, true}, s);
    Check(r.open == kRightGuns && r.closed == kClosed, "it stays while B is held, the right stick not needed");
    r = o.Step({0, 950, true}, s);
    Check(r.closed == kRightGuns, "B let go: it closes with a pick");
    o.Step({B, 1000, true}, s);
    r = o.Step({0, 1100, true}, s);
    Check(r.opened == kClosed && r.closed == kClosed, "a quick B opens nothing");
  }
  {
    Opener o;
    o.Step({B, 0, false}, s);
    OpenOut r = o.Step({B, 20, true}, s);
    r = o.Step({B, 900, true}, s);
    Check(r.open == kClosed, "the B that closed a menu, still held: no wheel");
    o.Step({0, 910, true}, s);
    o.Step({B, 1000, true}, s);
    r = o.Step({B, 1250, true}, s);
    Check(r.opened == kRightGuns, "a fresh B counts again");
  }
  {
    Opener o;
    o.Step({Y, 0, true}, s);
    o.Step({Y, 300, true}, s);
    o.Step({Y | B, 400, true}, s);
    OpenOut r = o.Step({B, 900, true}, s);
    Check(r.closed == kPowers, "B pressed during the powers wheel: it closes when Y is let go");
    r = o.Step({B, 2000, true}, s);
    Check(r.open == kClosed, "and the B still held from then opens nothing");
    Settings off = s;
    off.b_hold_ms = 0;
    Opener q;
    q.Step({B, 0, true}, off);
    Check(q.Step({B, 5000, true}, off).open == kClosed, "b_hold_ms 0: B never opens the wheel");
  }
  {
    Opener o;
    o.Step({RS, 0, true}, s);
    o.Step({RS | Y, 10, true}, s);
    OpenOut r = o.Step({Y, 20, true}, s);
    Check(r.closed == kRightGuns, "Y pressed during the gun wheel, then the stick let go: the gun wheel closes");
    r = o.Step({Y, 2000, true}, s);
    Check(r.open == kClosed, "the Y still held from before does not open the powers wheel");
  }
  {
    Opener o;
    o.Step({RS, 0, true}, s);
    OpenOut r = o.Step({RS, 10, false}, s);
    Check(r.cancelled && r.open == kClosed && r.closed == kClosed, "the level ends with a wheel open: closed, no pick");
    r = o.Step({RS, 20, true}, s);
    Check(r.open == kClosed, "back in a level with the stick still held: it needs a fresh click");
    o.Step({0, 30, false}, s);
    r = o.Step({RS, 40, false}, s);
    Check(r.open == kClosed, "out of a level a click opens nothing");
  }

  std::printf("where it hangs\n");
  {
    const float head[3] = {0.1f, 1.6f, 0.2f};
    float q[4];
    Turn(0, 0, q);
    Place p = PlaceWheel(head, q, s);
    Check(std::fabs(p.c[0] - 0.1f) < 1e-4f && std::fabs(p.c[1] - 1.6f) < 1e-4f && std::fabs(p.c[2] - (0.2f - 0.45f)) < 1e-4f,
          "looking straight ahead: 0.45 m in front of the eyes");
    Check(std::fabs(p.n[2] - 1.0f) < 1e-4f && std::fabs(p.r[0] - 1.0f) < 1e-4f, "facing the head, its right is the head's right");
    Turn(90, 0, q);
    p = PlaceWheel(head, q, s);
    Check(std::fabs(p.c[0] - (0.1f - 0.45f)) < 1e-4f && std::fabs(p.c[2] - 0.2f) < 1e-4f, "head turned 90 degrees left: the wheel is on the left");
    Turn(0, -80, q);
    p = PlaceWheel(head, q, s);
    const float drop = std::asin(-p.n[1]) * 57.29578f;
    Check(std::fabs(drop - (-40.0f)) < 0.1f, "looking at the feet: the wheel tilts down only 40 degrees");
    float roll[4] = {0, 0, std::sin(0.4f), std::cos(0.4f)};   // the head rolled
    p = PlaceWheel(head, roll, s);
    Check(std::fabs(p.u[1] - 1.0f) < 1e-4f, "a rolled head: the wheel stays upright");
  }

  std::printf("pointing\n");
  {
    const float head[3] = {0, 1.6f, 0};
    float q[4];
    Turn(30, 10, q);
    const Place p = PlaceWheel(head, q, s);
    const float hand[3] = {0.2f, 1.2f, -0.1f};
    float aim[7];
    int hits = 0;
    for (int k = 0; k < 8; ++k) {   // aim at the middle of each of 8 slices, 0.7 of the radius out
      const float a = k * 2.0f * 3.14159265f / 8.0f;
      const float x = std::sin(a) * 0.7f * p.half_m, y = std::cos(a) * 0.7f * p.half_m;
      const float at[3] = {p.c[0] + p.r[0] * x + p.u[0] * y, p.c[1] + p.r[1] * x + p.u[1] * y, p.c[2] + p.r[2] * x + p.u[2] * y};
      PointAt(hand, at, aim);
      if (SliceAt(p, aim, 8, s) == k) ++hits;
    }
    Check(hits == 8, "8 slices: pointing at each slice's middle lights that slice (0 at the top, clockwise)");
    float xy[2];
    PointAt(hand, p.c, aim);
    Check(SliceAt(p, aim, 8, s, xy) == -1 && std::fabs(xy[0]) < 1e-3f, "pointing at the middle: nothing lit");
    const float far_right[3] = {p.c[0] + p.r[0] * 0.6f, p.c[1] + p.r[1] * 0.6f, p.c[2] + p.r[2] * 0.6f};
    PointAt(hand, far_right, aim);
    Check(SliceAt(p, aim, 4, s) == 1, "pointing well past the rim on the right: still the right slice");
    float away[7];
    const float behind[3] = {hand[0] - p.n[0] * -1.0f, hand[1] - p.n[1] * -1.0f, hand[2] - p.n[2] * -1.0f};
    PointAt(hand, behind, away);
    Check(SliceAt(p, away, 8, s) == -1, "pointing back toward the body: nothing lit");
    Check(SliceAt(p, aim, 0, s) == -1, "an empty wheel: nothing lit");
    Check(SliceAt(p, aim, 1, s) == 0, "a wheel of one: anything off the middle lights it");
  }
  std::printf("round the hand (DRK-086)\n");
  {
    const float head[3] = {0.1f, 1.6f, 0.2f}, hand[3] = {0.35f, 1.25f, -0.15f};
    float q[4];
    Turn(0, 0, q);
    const Place p = PlaceAtHand(head, q, hand, s);
    Check(std::fabs(p.c[0] - hand[0]) < 1e-4f && std::fabs(p.c[1] - hand[1]) < 1e-4f && std::fabs(p.c[2] - hand[2]) < 1e-4f, "its middle is the hand");
    const float d[3] = {head[0] - hand[0], head[1] - hand[1], head[2] - hand[2]}, len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    Check((d[0] * p.n[0] + d[1] * p.n[1] + d[2] * p.n[2]) / len > 0.9999f, "it faces the eyes");
    Check(std::fabs(p.r[1]) < 1e-4f && p.u[1] > 0.0f, "upright: its left-right line is level");
    int hits = 0;
    for (int k = 0; k < 8; ++k) {
      const float a = k * 2.0f * 3.14159265f / 8.0f, x = std::sin(a) * 0.5f * p.half_m, y = std::cos(a) * 0.5f * p.half_m;
      const float at[3] = {hand[0] + p.r[0] * x + p.u[0] * y, hand[1] + p.r[1] * x + p.u[1] * y, hand[2] + p.r[2] * x + p.u[2] * y};
      if (SliceByHand(p, at, 8, s) == k) ++hits;
    }
    Check(hits == 8, "the hand moved 8 cm toward each of 8 slices lights that one");
    Check(SliceByHand(p, hand, 8, s) == -1, "not moved: nothing lit");
    const float bit[3] = {hand[0] + p.r[0] * 0.04f, hand[1] + p.r[1] * 0.04f, hand[2] + p.r[2] * 0.04f};
    Check(SliceByHand(p, bit, 8, s) == -1, "4 cm: still the middle");
    const float push[3] = {hand[0] - p.n[0] * 0.2f, hand[1] - p.n[1] * 0.2f, hand[2] - p.n[2] * 0.2f};
    Check(SliceByHand(p, push, 8, s) == -1, "pushed straight away from the eyes: nothing lit");
    Check(SliceByHand(p, push, 0, s) == -1, "an empty wheel: nothing lit");
    const float close[3] = {0.1f, 1.55f, 0.05f};
    const Place near_by = PlaceAtHand(head, q, close, s);
    const float cd[3] = {near_by.c[0] - head[0], near_by.c[1] - head[1], near_by.c[2] - head[2]};
    Check(std::fabs(std::sqrt(cd[0] * cd[0] + cd[1] * cd[1] + cd[2] * cd[2]) - s.near_m) < 1e-4f, "a hand at the face: the picture stands off 0.30 m");
    Check(SliceByHand(near_by, close, 8, s) == -1, "... and that hand still starts in the middle");
    const float under[3] = {0.1f, 1.0f, 0.2f};
    Turn(90, 0, q);
    const Place low = PlaceAtHand(head, q, under, s);
    Check(low.u[0] < -0.9f, "a hand straight under a head turned left: the top of the wheel is where the head looks");
  }
  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
