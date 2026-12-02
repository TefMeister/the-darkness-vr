// The Darkness VR: Jackie's hands bump into his own body, into each other and into the gun (2026-12-02, idea 1:
// "Jackie's hands and the guns bump into each other"). Pure logic, no SDK; vr_hand_ik.cpp feeds it, tests/body_touch/
// covers it.
//
// Tefa 2026-12-02: "yes please if you can make Jackies body collide with itself and the guns that is awesome. i'm sure
// that it need tuning, but awesome".
//
// The shapes, in the game's world units (about inches), all live-tunable through the bridge (touch.*):
//   the head   a ball just behind the eyes (the camera)
//   the chest  an upright capsule below and behind the eyes (the body's own up, the view's forward laid flat)
//   a hand     a ball at its grip point
//   the gun    a capsule along the slide and barrel of the gun in the right hand, in the right controller's own axes
// A hand inside a shape is pushed out along the shortest way, to the surface (hard, no spring: the hand is drawn there,
// the controller is wherever the player's real hand is). Order: the right hand against the body first (the gun rides
// on it), then the left hand against the body, the right hand and the gun, twice over (a hand caught between two
// shapes settles). A left hand docked on the gun is left alone: it is meant to be on it.
#pragma once

namespace dktouch {

struct Settings {
  // 2026-12-02 sizes from the body model's own collision capsules (PHYSCAPSULES, Jackie is ~32 units a metre, scaled
  // by 1.23 to the hands' 39.37) and the gun from 7 logged shots (the reader; modding-notes/2026-12-02d-...):
  int body = 1;               // 1 = the hands bump into the head and the chest
  int hands = 1;              // 1 = the two hands bump into each other
  int gun = 1;                // 1 = the free left hand bumps into the gun
  float hand_r = 1.8f;        // a hand's ball (the palm's grip point to the knuckles)
  float head_r = 4.7f;        // the head's ball (about 12 cm)
  float head_back = 2.8f;     // its middle this far behind the eyes
  float chest_top = 11.0f;    // the chest capsule from this far below the eyes ...
  float chest_bottom = 22.0f; // ... to this far (with the radius: chin to belt)
  float chest_back = 4.5f;    // its middle line this far behind the eyes
  float chest_r = 5.5f;       // its radius
  // the gun capsule along the slide, in the right controller's own axes (right, back along -Y, up the handle): the
  // pistol sits turned 28 degrees toward +X in the hand [measured 2026-12-02 from [SHOT] barrel lines, simulator]
  float gun_a[3] = {-0.88f, -0.67f, 1.22f};   // the slide's back end
  float gun_b[3] = {1.75f, -5.59f, 1.24f};    // the muzzle end
  float gun_r = 1.14f;
};

struct In {
  float eye[3];               // the camera, world
  float up[3];                // the body's up, world (unit)
  float fwd[3];               // the view's forward, world (need not be flat or unit)
  bool hand[2];               // 0 left, 1 right: a hand is there
  float pt[2][3];             // its point, world
  bool gun;                   // a gun is in the right hand
  float right_ax[3][3];       // the right controller's rows: right, back along the barrel, up the handle (unit)
  bool left_docked;           // the left hand is docked on the gun (left alone)
};

enum Hit { kNone = 0, kHead = 1, kChest = 2, kOtherHand = 4, kGun = 8 };

struct Out {
  float pt[2][3];             // where each hand is drawn
  unsigned hit[2];            // which shapes pushed it (Hit bits)
  float push[2];              // how far it was moved, world units
};

Out Step(const In& in, const Settings& s);

// The nearest point of the segment a-b to p (also for the tests).
void Closest(const float a[3], const float b[3], const float p[3], float out[3]);

}  // namespace dktouch
