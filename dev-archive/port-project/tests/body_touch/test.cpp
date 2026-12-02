// Tests for vr_body_touch_logic.cpp (2026-12-02). See README.txt.
#include <cmath>
#include <cstdio>

#include "../../src/vr_body_touch_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
float Dist(const float a[3], const float b[3]) {
  return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
}
bool Same(const float a[3], const float b[3]) { return Dist(a, b) < 1e-5f; }

// eyes at (0,0,60) looking along +x, up +z; the right controller 15 right (-y), 5 below, 15 ahead, held level:
// its rows: right = (0,-1,0), back along the barrel = (-1,0,0), up the handle = (0,0,1)
dktouch::In Base() {
  dktouch::In in{};
  in.eye[0] = 0; in.eye[1] = 0; in.eye[2] = 60;
  in.up[2] = 1;
  in.fwd[0] = 1; in.fwd[2] = -0.3f;          // looking a little down: laid flat by the code
  in.hand[0] = in.hand[1] = true;
  in.pt[1][0] = 15; in.pt[1][1] = -6; in.pt[1][2] = 55;
  in.pt[0][0] = 15; in.pt[0][1] = 12; in.pt[0][2] = 50;
  in.gun = true;
  in.right_ax[0][1] = -1; in.right_ax[1][0] = -1; in.right_ax[2][2] = 1;
  return in;
}
}  // namespace

int main() {
  const dktouch::Settings s;
  float c[3];
  std::printf("the nearest point on a segment\n");
  const float a[3] = {0, 0, 0}, b[3] = {10, 0, 0}, p1[3] = {5, 3, 0}, p2[3] = {-4, 1, 0}, p3[3] = {20, -2, 0};
  dktouch::Closest(a, b, p1, c); Check(c[0] == 5 && c[1] == 0, "a point beside the middle: straight across");
  dktouch::Closest(a, b, p2, c); Check(c[0] == 0, "a point before the start: the start");
  dktouch::Closest(a, b, p3, c); Check(c[0] == 10, "a point past the end: the end");

  std::printf("nothing touching\n");
  dktouch::In in = Base();
  dktouch::Out o = dktouch::Step(in, s);
  Check(Same(o.pt[0], in.pt[0]) && Same(o.pt[1], in.pt[1]) && o.hit[0] == 0 && o.hit[1] == 0, "hands in the open: untouched");

  std::printf("the head\n");
  in = Base(); in.pt[1][0] = 1; in.pt[1][1] = -1; in.pt[1][2] = 60;   // the right hand in the face
  o = dktouch::Step(in, s);
  const float head[3] = {-s.head_back, 0, 60};
  Check(o.hit[1] & dktouch::kHead, "the right hand in the face is pushed by the head");
  Check(std::fabs(Dist(o.pt[1], head) - (s.head_r + s.hand_r)) < 1e-3f, "to the surface of the head ball, no further");
  Check(o.pt[1][0] > in.pt[1][0], "out to the front");
  in = Base(); in.pt[1][0] = -s.head_back; in.pt[1][1] = 0; in.pt[1][2] = 60;
  o = dktouch::Step(in, s);
  Check(o.pt[1][0] > 0.0f, "a hand right in the head's middle goes out to the front");

  std::printf("the chest\n");
  in = Base(); in.pt[0][0] = 0; in.pt[0][1] = 2; in.pt[0][2] = 45;    // the left hand in the chest
  o = dktouch::Step(in, s);
  Check(o.hit[0] & dktouch::kChest, "the left hand in the chest is pushed by it");
  const float line[3] = {-s.chest_back, 0, 45};
  Check(std::fabs(Dist(o.pt[0], line) - (s.chest_r + s.hand_r)) < 1e-3f, "to the chest's surface");
  Check(std::fabs(o.pt[0][2] - 45.0f) < 1e-4f, "sideways out, not up or down (the capsule stands upright)");
  in = Base(); in.pt[0][0] = 3; in.pt[0][1] = 0; in.pt[0][2] = 60 - s.chest_bottom - 8;   // below the chest
  o = dktouch::Step(in, s);
  Check(!(o.hit[0] & dktouch::kChest), "a hand well below the chest's end: untouched");
  in = Base(); in.pt[0][0] = 0; in.pt[0][1] = 2; in.pt[0][2] = 45; in.fwd[0] = 0; in.fwd[1] = 1; in.fwd[2] = 0;
  o = dktouch::Step(in, s);
  Check((o.hit[0] & dktouch::kChest) && o.pt[0][1] > 2.0f, "turned to face +y, the chest moves with the view: pushed out front");

  std::printf("the other hand and the gun\n");
  in = Base(); in.pt[0][0] = 15; in.pt[0][1] = -5; in.pt[0][2] = 55;  // the left hand on the right hand
  o = dktouch::Step(in, s);
  Check(o.hit[0] & dktouch::kOtherHand, "the left hand on the right hand is pushed by it");
  Check(Dist(o.pt[0], in.pt[1]) >= 2 * s.hand_r - 1e-3f, "they no longer overlap");
  Check(Same(o.pt[1], in.pt[1]), "the right hand (the gun hand) does not give way");
  in = Base(); in.pt[0][0] = 15 + 4; in.pt[0][1] = -6; in.pt[0][2] = 55 + s.gun_a[2] + 0.3f;   // on the barrel, 4 ahead
  o = dktouch::Step(in, s);
  Check(o.hit[0] & dktouch::kGun, "the left hand on the barrel is pushed by the gun");
  Check(o.pt[0][2] > in.pt[0][2], "out upward (it came from above)");
  in.left_docked = true;
  o = dktouch::Step(in, s);
  Check(Same(o.pt[0], in.pt[0]) && o.hit[0] == 0, "docked on the gun: left alone");
  in = Base(); in.pt[0][0] = 15 + 4; in.pt[0][1] = -6; in.pt[0][2] = 55 + s.gun_a[2] + 0.3f; in.gun = false;
  o = dktouch::Step(in, s);
  Check(!(o.hit[0] & dktouch::kGun), "no gun in hand: no gun to bump");
  in = Base(); in.pt[0][0] = 15 - 12; in.pt[0][1] = -6; in.pt[0][2] = 55 + s.gun_a[2];   // behind the gun, by the face
  o = dktouch::Step(in, s);
  Check(!(o.hit[0] & dktouch::kGun), "behind the gun's back end: the gun does not reach");

  std::printf("switches\n");
  dktouch::Settings off = s; off.body = 0; off.hands = 0; off.gun = 0;
  in = Base(); in.pt[1][0] = 1; in.pt[1][2] = 60; in.pt[0][0] = 15; in.pt[0][1] = -5; in.pt[0][2] = 60;
  o = dktouch::Step(in, off);
  Check(Same(o.pt[0], in.pt[0]) && Same(o.pt[1], in.pt[1]), "all three off: nothing moves");
  in = Base(); in.hand[0] = false; in.pt[0][0] = 0; in.pt[0][1] = 0; in.pt[0][2] = 50;
  o = dktouch::Step(in, s);
  Check(Same(o.pt[0], in.pt[0]), "a hand that is not there is not moved");
  in = Base(); in.fwd[0] = 0; in.fwd[2] = -1; in.pt[1][0] = 0.5f; in.pt[1][2] = 60;   // looking straight down
  o = dktouch::Step(in, s);
  Check(std::isfinite(o.pt[1][0]) && std::isfinite(o.pt[1][2]), "looking straight down: no blow-up");

  std::printf("PASSES=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
