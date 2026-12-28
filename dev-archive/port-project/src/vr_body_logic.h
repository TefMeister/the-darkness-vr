// The Darkness VR: Enhanced VR Presence's Body tab on the port, the rules (2026-12-28, DRK-039). Pure logic, no SDK;
// vr_body.cpp reads body.json and writes Jackie's bones, tests/body/ covers this.
//
// Tefa, 2026-12-28: "please work on bringing full functionality of EVP to the darkness".
//
// THE FILE is Village's: {"joints": {"L_UpperArm": {"length": 10, "width": -5, "size": 0}, ...}}, each number a change
// in percent, -50 .. 50, 0 = as the game made it. Parts: Shoulder, UpperArm, Forearm, Hand, Thigh, Shin, each L_ / R_.
//
// WHAT EACH NUMBER DOES (Village's sums, bodyposer.cpp along() / across()):
//   along an arm bone  = (1 + length) * (1 + size)      the bone longer: build 2 (2026-12-28), needs the arm solve told
//   across a limb bone = (1 + width) * (1 + size)       thicker, nothing below it moves
//   a hand             = (1 + size), all ways, with its fingers; the weapon keeps its own size
//   the shoulder       = (1 + length) on the way from the collar's joint to the arm's
// (Build 1 counted a limb's SIZE across only.) A LEG takes a width only, here and in Village: a leg's length or size in
// the file is not done (NotYet counts them).
//
// THE SUMS. The engine composes  world[b] = (turn by local[b] about b's bind pivot) * world[parent]  with row vectors
// (v' = v * M), locals in the model's bind axes (vr_hand_poser_link.cpp). A scale S laid BEFORE a bone's local
// (local' = S * local) scales that bone's own points about its pivot, in the bind pose's axes; its children would
// inherit it, so each child's local is followed by the inverse (child' = child * S^-1). For a chain root - middle - end:
//   root' = Sr * root,   middle' = Sm * middle * Sr^-1,   end' = Se * end * Sm^-1,   a kept child' = child * Se^-1
// Sr scales by `along` on the line root -> middle and by `across` square to it: the middle's pivot lies on that line, so
// it moves out by exactly `along` and no further word is needed for it. A local's row 3 is MINUS the bone's own movement
// in the same axes [inferred-static 2026-12-28, engine-research/2026-12-28-reader-body-lengths-where-from.md].
//
// THE SOLVE. The game's arm solve measures the arm as it stands, so it has to be shown the longer one first and the
// stretch above laid on after it. MovesOf gives the four steps both halves use (vr_body.cpp, BeforeSolve / Apply).
#pragma once

#include <string>

namespace dklimbs {

enum Part : int { kShoulder, kUpper, kFore, kHand, kThigh, kShin, kParts };
constexpr float kPctMax = 50.0f;             // Village's PCT_MAX: every number is held to -50 .. 50 percent

struct Tune { float length = 0.0f, width = 0.0f, size = 0.0f; };
struct Body {
  Tune t[2][kParts];                         // [0] the file's L_ parts, [1] its R_ parts
  int not_done = 0;                          // numbers in the file no build does: a leg's length or size
};

// body.json's text. False = not a whole object (caught half-written): keep what was read before.
bool Parse(const std::string& text, Body* out);

// The factor ACROSS a part's bone (1 = the game's own). The hand's is its whole size.
float Across(const Tune& t, Part p);
// The factor ALONG a part's bone: the arm's three lengths; 1 for a hand and a leg.
float Along(const Tune& t, Part p);
// How many numbers of the file ask for something the port does not do (a leg's length or size).
int NotYet(const Body& b);

// One limb's factors, all 1 = the game's own.
struct Factors {
  float before = 1.0f;                             // the shoulder: the way from the parent's joint to the root's
  float along_root = 1.0f, across_root = 1.0f;     // the upper arm / the thigh
  float along_mid = 1.0f, across_mid = 1.0f;       // the forearm / the shin
  float end_size = 1.0f;                           // the hand
  bool Lengths() const { return before != 1.0f || along_root != 1.0f || along_mid != 1.0f; }   // a joint moves: the solve must know
  bool Any() const { return Lengths() || across_root != 1.0f || across_mid != 1.0f || end_size != 1.0f; }
};
// One side's arm (shoulder, upper arm, forearm, hand) or leg (thigh, shin) out of the file.
Factors ArmOf(const Tune t[kParts]);
Factors LegOf(const Tune t[kParts]);

// The row-vector 3x3 that scales by `along` on the unit line d and by `across` square to it.
void ScaleRows(const float d[3], float along, float across, float s[3][3]);
void Mul(const float a[3][3], const float b[3][3], float out[3][3]);   // out = a * b (out may not be a or b)
void Through(const float v[3], const float m[3][3], float out[3]);     // out = v * m (out may not be v)

// How far each joint moves, in the bind pose's axes. Pivots are the bones' bind pivots (model axes).
struct Moves {
  float root[3];      // the root's joint, away from the parent's (the shoulder)
  float mid[3];       // the middle's joint, along the root's bone
  float end[3];       // the end's joint, along the middle's bone
  float keep[3];      // the kept child's joint (the grip point), away from the end's: a bigger hand holds it further out
};
void MovesOf(const float p_parent[3], const float p_root[3], const float p_mid[3], const float p_end[3],
             const float p_keep[3], const Factors& f, Moves* out);

// A chain's three locals (rows; only the 3x3) scaled in place.
struct Chain { float root[3][3], mid[3][3], end[3][3]; };
void ScaleChain(const float p_root[3], const float p_mid[3], const float p_end[3], const Factors& f, Chain* io);
// A child of the end bone that keeps its own size (the weapon's bone on a hand): child' = child * (1 / end_size). Its
// movement (row 3) is measured in the hand's axes, so it shrinks by the same: the weapon stays where it was.
void KeepSize(float end_size, float child[3][3], float move[3]);

}  // namespace dklimbs
