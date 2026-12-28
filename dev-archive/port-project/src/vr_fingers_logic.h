// The Darkness VR: every finger bone its own shape, a finger that would be inside something bends out of the way
// (2026-12-17, DRK-043). Pure logic, no SDK; vr_fingers.cpp feeds it the port's joints, tests/fingers/ covers it.
//
// Tefa, 2026-12-17: "getting the darkness collision working like you did with re8 yesterday".
//
// The sums are Village's, whole and unchanged: fingermath.h (visceral-re8-vr rebuild2, 2026-12-16; tubes with round
// ends, the vote of every overlapping shape weighed by depth, the bend as a SHARE of what clears the overlap). What
// is added here is only a list: in Village a finger met the other arm alone; here it also meets the gun in the other
// hand and the two Darkness heads, so the vote runs over a list of tubes (the other arm's 17 shapes, then the rest).
// Vote() is fingermath's turn_of() over that list, sum for sum (tests/fingers checks the two give the same numbers).
// Everything in METRES, as fingermath.h is.
#pragma once

#include "fingermath.h"

namespace dkfingers {

namespace fm = vr8::fingermath;

constexpr int kHands = 2;            // 0 = the left hand, 1 = the right (the app's order)
constexpr int kThings = 96;          // tubes a hand's fingers can meet besides the other arm (the gun or its 64 shapes, the heads)
constexpr int kWithGun = 100;        // Out.with: the gun's tube; kWithHead + 100 * head + segment: a Darkness head's
constexpr int kWithHead = 200;
constexpr int kWithGunShape = 2000;   // Out.with: kWithGunShape + n = tube n of the gun's own shapes (gunshapes.json, vr_spheres.cpp)
constexpr int kWithSphere = 1000;     // Out.with: kWithSphere + n = the other arm's added zone sphere n (handzones.json, vr_spheres.cpp)

struct Settings {
  int on = 1;                        // the whole thing
  int arm = 1, gun = 1, snakes = 1;  // against the other arm, the gun in the other hand, the Darkness heads
  int spheres = 1;                   // against the other arm's added zone spheres (2026-12-28, DRK-039)
  // FIRST GUESSES, every one a live value (Village's numbers of 2026-12-16, the ones Tefa wore and steered there)
  fm::Sizes sizes{0.0100f, 0.0090f, 0.0080f, 0.0110f, 0.0300f, 0.0400f};
  fm::BendRule rule{0.35f, 3.0f, 2.0f, 0.25f, 2.0f, 1.25f, 0.015f, 0.25f};
  float max_deg = 50.0f;             // a finger gives way this far, the rest is the hand's push (vr_body_touch.cpp)
  float thumb_max_deg = 12.0f;       // the thumb far less (Tefa on Village b243: "thumb does bend way too far")
};

struct Hand {
  bool there;                        // its joints are known this frame
  fm::V finger[fm::FINGERS][fm::BONES];   // index, middle, ring, little, thumb; knuckle, middle joint, last joint
  fm::V wrist, elbow;
  fm::V axis[fm::FINGERS];           // each finger's bending line at its knuckle, in the world (unit)
  int things;                        // what THIS hand's fingers can meet besides the other arm
  fm::Tube thing[kThings];
  int thing_id[kThings];             // what is reported in Out.with for it
  int extras;                        // 2026-12-28 (DRK-039): zone spheres added to THIS arm in the app; the OTHER hand's fingers meet them
  fm::Tube extra[fm::EXTRA_MAX];
  bool skip_arm;                     // this hand is meant to be on the other one (docked on the gun): it bends to nothing
};

struct In { Hand hand[kHands]; };

struct State { float bend[kHands][fm::FINGERS] = {}; };   // degrees, + = the way the finger's own line turns

struct Out {
  float bend[kHands][fm::FINGERS];   // what the finger joints are to be turned by in the NEXT frame
  float gap_mm[kHands][fm::FINGERS]; // the smallest gap now (negative = inside); 1e6 = nothing near
  int with[kHands][fm::FINGERS];     // what that gap is to (0..16 the other arm's shape, kWithGun, kWithHead ..), -1 none
  float along[kHands][fm::FINGERS], lever_m[kHands][fm::FINGERS];
};

// fingermath's turn_of() over a list of tubes. Also gives the smallest gap of the finger to the list and which tube.
fm::Turn Vote(const fm::Arm& me, int f, const fm::Knuckle& k, const fm::Tube* list, int n, float lever_min_m,
              float* gap_m, int* nearest);

Out Step(const In& in, const Settings& s, State* st);

}  // namespace dkfingers
