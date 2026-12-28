// The Darkness VR: Enhanced VR Presence's Body tab on the port, the rules (2026-12-28, DRK-039). Pure logic, no SDK;
// vr_body.cpp reads body.json and writes Jackie's bones, tests/body/ covers this.
//
// Tefa, 2026-12-28: "please work on bringing full functionality of EVP to the darkness".
//
// THE FILE is Village's: {"joints": {"L_UpperArm": {"length": 10, "width": -5, "size": 0}, ...}}, each number a change
// in percent, -50 .. 50, 0 = as the game made it. Parts: Shoulder, UpperArm, Forearm, Hand, Thigh, Shin, each L_ / R_.
//
// BUILD 1 DOES WIDTH AND SIZE, NOT LENGTH. A part is made thicker ACROSS its bone (the line from its joint to the next
// joint stays as long as it was), a hand bigger as a whole with its fingers. So nothing below a part moves: the hand
// stays on the controller with no word to the game's arm solve. LENGTH (and a limb's SIZE along its bone, and the
// shoulder) needs the solve to know the new length; that is build 2 (engine-research/2026-12-28-body-tab-plan.md).
// Until then a limb's SIZE counts across only.
//
// THE SUMS. The engine composes  world[b] = (turn by local[b] about b's bind pivot) * world[parent]  with row vectors
// (v' = v * M), locals in the model's bind axes (vr_hand_poser_link.cpp). A scale S laid BEFORE a bone's local
// (local' = S * local) scales that bone's own points about its pivot, in the bind pose's axes; its children would
// inherit it, so each child's local is followed by the inverse (child' = child * S^-1). For a chain root - middle - end:
//   root' = Sr * root,   middle' = Sm * middle * Sr^-1,   end' = Se * end * Sm^-1,   a kept child' = child * Se^-1
// With Sr scaling only ACROSS the line root -> middle, the middle's pivot does not move, and so on down the chain.
#pragma once

#include <string>

namespace dklimbs {

enum Part : int { kShoulder, kUpper, kFore, kHand, kThigh, kShin, kParts };
constexpr float kPctMax = 50.0f;             // Village's PCT_MAX: every number is held to -50 .. 50 percent

struct Tune { float length = 0.0f, width = 0.0f, size = 0.0f; };
struct Body { Tune t[2][kParts]; };          // [0] the file's L_ parts, [1] its R_ parts

// body.json's text. False = not a whole object (caught half-written): keep what was read before.
bool Parse(const std::string& text, Body* out);

// The factor ACROSS a part's bone that this build applies (1 = the game's own). The hand's is its whole size.
float Across(const Tune& t, Part p);
// How many parts of the file ask for something this build does not do yet (a length, a shoulder).
int NotYet(const Body& b);

// The row-vector 3x3 that scales by `along` on the unit line d and by `across` square to it.
void ScaleRows(const float d[3], float along, float across, float s[3][3]);
void Mul(const float a[3][3], const float b[3][3], float out[3][3]);   // out = a * b (out may not be a or b)

// A chain's three locals (rows; only the 3x3) scaled in place. Pivots are the bones' bind pivots (model axes).
// across_root / across_mid: the root's and the middle's thickness; end_size: the end bone's whole size.
struct Chain { float root[3][3], mid[3][3], end[3][3]; };
void ScaleChain(const float p_root[3], const float p_mid[3], const float p_end[3], float across_root, float across_mid,
                float end_size, Chain* io);
// A child of the end bone that keeps its own size (the weapon's bone on a hand): child' = child * (1 / end_size).
void KeepSize(float end_size, float child[3][3]);

}  // namespace dklimbs
