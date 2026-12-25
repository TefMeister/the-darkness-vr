// Tests for vr_holster_logic.cpp (2026-11-30). See README.txt.
#include <cmath>
#include <cstdio>

#include "../../src/vr_holster_logic.h"

using namespace dkhol;
static int fails = 0;
static void Check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
  if (!ok) ++fails;
}

// a head at 1.7 m turned `yaw_deg` to the right (and pitched `pitch_deg` down), the right hand at a place from the head
static In At(float yaw_deg, float pitch_deg, float right, float up, float fwd, bool grip) {
  In in{};
  const float yaw = yaw_deg * 3.14159265f / 180.0f, pitch = -pitch_deg * 3.14159265f / 180.0f;
  // q = yaw about -Y (to the right) then pitch about the head's X
  const float qy[4] = {0, std::sin(-yaw / 2), 0, std::cos(-yaw / 2)};
  const float qx[4] = {std::sin(pitch / 2), 0, 0, std::cos(pitch / 2)};
  // q = qy * qx
  in.head_q[3] = qy[3] * qx[3] - qy[1] * 0 - 0;
  in.head_q[0] = qy[3] * qx[0];
  in.head_q[1] = qy[1] * qx[3];
  in.head_q[2] = -qy[1] * qx[0];
  in.head_q[3] = qy[3] * qx[3];
  in.head_p[0] = 0.3f; in.head_p[1] = 1.7f; in.head_p[2] = -0.2f;
  const float f[3] = {std::sin(yaw), 0, -std::cos(yaw)}, r[3] = {std::cos(yaw), 0, std::sin(yaw)};
  for (int i = 0; i < 3; ++i) in.hand_p[i] = in.head_p[i] + r[i] * right + f[i] * fwd;
  in.hand_p[1] += up;
  in.grip = grip;
  return in;
}

int main() {
  Settings s;
  {
    float yaw = 0;
    In in = At(0, 0, 0.2f, -0.35f, 0.1f, false);
    Place p = FromHead(in.head_p, in.head_q, in.hand_p, &yaw);
    Check(std::fabs(p.right_m - 0.2f) < 1e-3f && std::fabs(p.up_m + 0.35f) < 1e-3f && std::fabs(p.forward_m - 0.1f) < 1e-3f,
          "head straight: the hand's place is read back");
    In in2 = At(90, 0, 0.2f, -0.35f, 0.1f, false);
    p = FromHead(in2.head_p, in2.head_q, in2.hand_p, &yaw);
    Check(std::fabs(p.right_m - 0.2f) < 1e-3f && std::fabs(p.forward_m - 0.1f) < 1e-3f, "head turned 90 right: the same place");
    In in3 = At(-135, 30, 0.2f, -0.35f, 0.1f, false);
    p = FromHead(in3.head_p, in3.head_q, in3.hand_p, &yaw);
    Check(std::fabs(p.right_m - 0.2f) < 1e-3f && std::fabs(p.forward_m - 0.1f) < 1e-3f,
          "head turned 135 left and looking 30 down: the same place (only the turn counts)");
  }
  {
    Holsters h;
    Out o = h.Step(At(0, 0, 0.2f, -0.35f, 0.1f, false), s);
    Check(o.inside == kRightHip && o.pressed == kNoSpot, "hand at the right hip, no grip: inside, nothing pressed");
    o = h.Step(At(0, 0, 0.2f, -0.35f, 0.1f, true), s);
    Check(o.pressed == kRightHip, "grip squeezed at the right hip: pressed right hip");
    o = h.Step(At(0, 0, 0.2f, -0.35f, 0.1f, true), s);
    Check(o.pressed == kNoSpot, "grip still held: no second press");
  }
  {
    Holsters h;
    h.Step(At(0, 0, 0.4f, 0.0f, 0.4f, true), s);
    Out o = h.Step(At(0, 0, -0.15f, -0.1f, -0.1f, true), s);
    Check(o.inside == kLeftShoulder && o.pressed == kNoSpot, "grip held from outside into the left shoulder: no press");
    h.Step(At(0, 0, -0.15f, -0.1f, -0.1f, false), s);
    o = h.Step(At(0, 0, -0.15f, -0.1f, -0.1f, true), s);
    Check(o.pressed == kLeftShoulder, "let go and squeeze again in the left shoulder: pressed");
  }
  {
    Holsters h;
    Out o = h.Step(At(0, 0, 0.3f, 0.0f, 0.4f, true), s);
    Check(o.inside == kNoSpot && o.pressed == kNoSpot, "grip squeezed in front of the body: nothing");
  }
  {
    Holsters h;
    h.Step(At(0, 0, 0.2f, -0.35f, 0.1f, false), s);
    Out o = h.Step(At(0, 0, 0.2f, -0.35f + 0.22f, 0.1f, false), s);
    Check(o.inside == kRightHip, "22 cm up from the hip spot: still inside (leave at 26)");
    o = h.Step(At(0, 0, 0.2f, -0.35f + 0.27f, 0.1f, false), s);
    Check(o.inside != kRightHip, "27 cm up: out of the hip");
  }
  {
    Holsters h;
    Out o = h.Step(At(30, 0, -0.2f, -0.35f, 0.1f, false), s);
    h.Step(At(30, 0, -0.2f, -0.35f, 0.1f, false), s);
    o = h.Step(At(30, 0, -0.2f, -0.35f, 0.1f, true), s);
    Check(o.pressed == kLeftHip, "head turned 30 right, grip at the left hip: pressed left hip");
  }
  {   // 2026-12-11 (DRK-039): ToRoom is FromHead the other way: a spot from the head, as a room point, reads back as itself
    const float yaws[3] = {0.0f, 30.0f, -120.0f};
    for (float yaw : yaws) {
      In in = At(yaw, 20, 0, 0, 0, false);
      float pt[3], last = 0.0f;
      ToRoom(in.head_p, in.head_q, s.spot[kLeftShoulder], pt);
      const Place back = FromHead(in.head_p, in.head_q, pt, &last);
      const Place& want = s.spot[kLeftShoulder];
      Check(std::fabs(back.right_m - want.right_m) < 1e-4f && std::fabs(back.up_m - want.up_m) < 1e-4f && std::fabs(back.forward_m - want.forward_m) < 1e-4f,
            "a spot laid into the room and read back from the head is the same spot (head turned, looking down)");
    }
  }
  {   // 2026-12-25 (DRK-063): the right back, Silent Hill 2's place
    Holsters h;
    Out o = h.Step(At(0, 0, 0.22f, -0.35f, -0.30f, true), s);
    Check(o.pressed == kRightBack, "grip behind the right hip: the right back");
    for (int k = 0; k < kSpots; ++k) {
      Holsters each;
      const Place& p = s.spot[k];
      Check(each.Step(At(0, 0, p.right_m, p.up_m, p.forward_m, true), s).pressed == k, SpotName(k));
    }
    float nearest = 9.0f;
    for (int k = 0; k < kSpots; ++k) if (k != kRightBack) nearest = std::fmin(nearest, h.Step(At(0, 0, 0.22f, -0.35f, -0.30f, false), s).dist_m[k]);
    Check(nearest > s.leave_m, "every other spot is further from it than the leaving distance");
  }
  std::printf("FAILS=%d\n", fails);
  return fails;
}
