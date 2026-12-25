// The Darkness VR: the weapon spots on the body and the right grip that takes a weapon out of one (2026-11-30,
// DRK-015). Pure logic, no SDK: one controller sample in, "the right grip was squeezed at spot k" out.
// vr_holsters.cpp feeds it from the pad thread; tests/holsters/ covers it.
//
// The spots are the shared Visceral layout (Tefa 2026-11-13/14: "holsters in all the same spots and how they work";
// "RG at a holster swaps the held gun for that holster's"), with Silent Hill 2's numbers, the ones tuned in the headset
// there (settings.h HOLSTER_SPOTS): right hip, right shoulder, left shoulder, left hip, from the headset, turning with
// the head's left / right turn only (never its up / down).
#pragma once

namespace dkhol {

constexpr int kSpots = 5;   // 2026-12-25 (DRK-063): the right back too; the left back is kept for the second gun (DRK-065)
enum Spot { kRightHip = 0, kRightShoulder = 1, kLeftShoulder = 2, kLeftHip = 3, kRightBack = 4, kNoSpot = -1 };
const char* SpotName(int spot);

struct Place { float right_m, up_m, forward_m; };

struct Settings {
  Place spot[kSpots] = {{0.20f, -0.35f, 0.10f},     // right hip
                        {0.15f, -0.10f, -0.10f},    // right shoulder
                        {-0.15f, -0.10f, -0.10f},   // left shoulder
                        {-0.20f, -0.35f, 0.10f},    // left hip
                        {0.22f, -0.35f, -0.30f}};   // right back (SH2 HOLSTER_SPOTS, worn there)
  float enter_m = 0.18f;    // the hand counts as in a spot this near (SH2 HOLSTER_ENTER_CM)
  float leave_m = 0.26f;    // and stays in it until this far (SH2 HOLSTER_LEAVE_CM)
};

// OpenXR local space: +X right, +Y up, -Z forward, metres.
struct In {
  float head_p[3];
  float head_q[4];          // x y z w
  float hand_p[3];          // the right controller's grip point
  bool grip;                // the right grip squeezed
};

struct Out {
  int inside;               // the spot the right hand is in now (kNoSpot = none)
  int pressed;              // the spot the right grip was squeezed at, this sample only (kNoSpot = none)
  float dist_m[kSpots];     // the right hand's distance from each spot
};

// The hand's place from the head, along the head's flat right, up and flat forward (metres).
Place FromHead(const float head_p[3], const float head_q[4], const float hand_p[3], float* last_yaw);
// 2026-12-11 (DRK-039): the other way: a place from the head as a point in the room (for showing a spot).
void ToRoom(const float head_p[3], const float head_q[4], const Place& place, float out[3]);

class Holsters {
 public:
  // A squeeze counts only on its rising edge, and only inside a spot: a grip already held when the hand comes into a
  // spot does nothing (the hand passing a hip while holding something else never swaps the gun).
  Out Step(const In& in, const Settings& s);

 private:
  int inside_ = kNoSpot;
  bool grip_was_ = false;
  float yaw_ = 0.0f;        // the head's last flat turn, kept when it looks straight down
};

}  // namespace dkhol
