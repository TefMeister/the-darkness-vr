// The Darkness VR: the two Darkness heads bend away from Jackie's hands and spring back (2026-12-02, DRK-022).
// Pure logic, no SDK; vr_heads.cpp feeds it and writes the result into the game's bone table; tests/heads/ covers it.
//
// Tefa 2026-12-02: "jackies hand colliding with the darkness"; asked what first: "Both, pushed first" (the head bends
// away from the hand and springs back; the hiss, the colour and the anger come after).
//
// THE HEADS ARE SNAKES OF BONES [measured 2026-12-02, static: models\characters\darkness\hugin_01_00.xmd (48 bones)
// and munin_01_00.xmd (47), their SKELETON / NODES blocks]:
//   bone 0        the root
//   bones 1..10   THE NECK, one chain (a joint every ~1.1 units, x -12.21 .. -1.75)
//   bone 11       THE HEAD (x -0.67), parent of the eyes, the snout (20, 41), the jaw (25 ..) and bone 47 (hugin only)
//   35 36 37 38 46  side bones on the neck (parents 3, 6, 8, 10, 1)
// Model units = world units (about inches).
// The push: each hand is a ball. A neck joint or the head nearer to a hand than the two radii is pushed straight away
// from it by the overlap; the joints between it and the root follow less and less (the root stays put), everything
// beyond it follows whole. The push is eased in and out by a spring, so the head swings back when the hand leaves.
// Positions only: the bones are shifted, not turned (a push is a few units on a neck 12 long).
#pragma once

namespace dkheads {

constexpr int kChain = 11;          // the bones 1 .. 11: ten neck joints and the head
constexpr int kSnout = 41;          // the head's front, a second contact point of the head
constexpr int kHeadBone = 11;
constexpr int kMaxBones = 48;
constexpr int kMinBones = 47;

struct Settings {
  float hand_r = 2.0f;        // a hand's ball, world units (about 5 cm)
  float neck_r = 1.6f;        // the neck's thickness as a ball at each joint
  float head_r = 2.8f;        // the head's ball, at the head bone and at the snout
  float max_push = 7.0f;      // no joint is ever moved further than this
  float stiff = 220.0f;       // the spring: how hard the push is followed (1 / s^2)
  float damp = 16.0f;         // and how fast the swing dies (1 / s); below 2 * sqrt(stiff) = it swings past a little
};

struct In {
  float joint[kChain][3];     // world positions of bones 1 .. 11 as the game set them this frame
  float snout[3];             // world position of bone 41
  bool hand[2];               // a hand is there (0 left, 1 right)
  float hand_pt[2][3];        // its world position
  float dt;                   // seconds since the last step of THIS head
};

struct State {
  float off[kChain][3] = {};  // the push each joint has now
  float vel[kChain][3] = {};
  bool touching = false;
};

struct Out {
  float off[kChain][3];       // add to the positions of bones 1 .. 11
  bool touching;              // a hand is inside the head or the neck now
  bool touched;               // ... and was not on the step before (one per touch)
  int joint;                  // the joint pushed deepest (0 .. 10 = bones 1 .. 11), -1 none
  float depth;                // how deep the deepest overlap is, world units
};

// Which chain joint's push bone `b` of a head takes: 0 .. 10 (= bones 1 .. 11), or -1 = the bone is not moved.
int ChainOf(int bone);

// The push the hands ask for now, before the spring (also used by the tests).
void Target(const In& in, const Settings& s, float target[kChain][3], int* joint, float* depth);

Out Step(const In& in, const Settings& s, State* st);

}  // namespace dkheads
