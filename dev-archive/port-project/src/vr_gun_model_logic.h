// The Darkness VR: a gun's own moving parts, seen (2026-12-02, DRK-015: the 1911; 2026-12-23, b093: every gun with a part).
// Pure logic, no SDK; vr_gun_model.cpp feeds it and writes the result into the game's bone table; tests/gun_model/.
//
// Tefa 2026-12-01: "a mag actually shows up in hand and that also drops out of the gun"; "games own [models] if you can
// use them"; 2026-12-02: "getting a mag in hand or the slides to move when racking".
//
// THE GAME'S OWN PISTOL HAS THE PARTS [measured 2026-12-02, static: models\weapons\gun_1911.xmd read out of
// GUIPrecache.XDF + GameContext_Create.XDF, its SKELETON / NODES and BONEDEFORM blocks]: 5 bones, every point of the
// model tied to exactly one of them:
//   bone 0  1012 points  the frame (x -1.94 .. 6.07, z -2.99 .. 1.61)
//   bone 1     0 points  the parent of 2, 3, 4
//   bone 2   532 points  THE SLIDE      (x -0.86 .. 6.00, z 0.46 .. 1.78), pivot (1.89, 0, 1.06)
//   bone 3    98 points  the hammer     (x -1.30 .. -0.54, z 0.44 .. 1.54), pivot (-0.74, 0, 0.65)
//   bone 4    74 points  THE MAGAZINE   (x -1.38 .. 0.99, y +-0.25, z -3.03 .. 1.16), pivot (0.33, 0, 0.77); 4.3 long,
//                        leaning (0.18, 0, 0.98) like the handle
// The model's own space: +x along the barrel to the muzzle, +z up, units = world units (about inches).
// So nothing new has to be drawn: the slide is moved back along -x, the magazine is moved down its own length, let
// fall, or folded away; and the magazine in the LEFT hand is the game's second pistol (the left-hand record the one-gun
// rule hides) drawn with everything but its magazine folded away.
//
// 2026-12-23 (DRK-039 / DRK-027, port b093): the same for the other guns. The rules below speak of two PARTS, the one that
// is pulled back (a slide, a handle, a bolt, a pump) and the magazine; which BONE each is on a gun, and the magazine's
// way out of it, stands in the gun's row of vr_gun_table.cpp (dkgt::Parts). BoneOf lays the answer on a skeleton.
#pragma once

namespace dkgm {

struct Settings {
  float back[3] = {-1.0f, 0.0f, 0.0f};          // the pulled part's way back in the model
  float mag_down[3] = {-0.18f, 0.0f, -0.98f};   // the magazine's way out of the gun in the model (the gun's row; this = the 1911's)
  float mag_out = 2.0f;        // "half way in": how far the magazine still sticks out (vr_gun_parts.h has the same number)
  float fall = 386.0f;         // the dropped magazine speeds up by this (world units a second a second: about 1 g)
  float fall_s = 0.35f;        // and is gone after this long
};

struct In {
  float slide_back;            // how far the slide / handle / pump is back, world units (vr_one_gun.cpp)
  bool mag_in_gun;             // a magazine sits in the gun
  float drop_s;                // seconds since the old magazine left the gun; < 0 = none is falling
  float well_in;               // a magazine in the well: 0 = half way .. 1 = home; < 0 = none there
  bool mag_in_hand;            // a magazine is in the left hand
  // 2026-12-22 (DRK-039 Moves): Enhanced VR Presence plays the magazine's pull: the right gun's own magazine is drawn
  // moved by mag_off (the model's space), whatever the reload says; nothing else of the gun changes for it
  bool mag_move;
  float mag_off[3];
};

struct Bone {
  bool hide;                   // folded away (every point of it drawn at one spot: nothing to see)
  float off[3];                // moved by this in the model's own space
};

struct Out {
  bool right_changes;          // the right-hand gun differs from the game's own pose at all
  Bone rack;                   // its slide / handle / bolt / pump
  Bone mag;                    // its magazine
  bool left_draw;              // the left-hand record is drawn (as a magazine: everything but its magazine folded away)
  float left_off[3];           // and its magazine moved by this in the model's own space (LeftOff; 0 = where the model has it)
};

Out Step(const In& in, const Settings& s);
// What becomes of bone b of a skeleton whose pulled part is bone rack_bone and whose magazine is mag_bone (-1 = the gun has
// none): the right hand's gun (left = false), or the left-hand record standing in as a magazine (left = true).
Bone BoneOf(const Out& o, bool left, int b, int rack_bone, int mag_bone);

// 2026-12-27 (DRK-069, "Mags need to appear in hand for all guns"): WHERE THE LEFT HAND'S MAGAZINE SITS. The left copy of
// the gun is held as the game holds a second gun: the model's origin (the top of the pistol grip, on every gun) in the
// hand. A pistol's magazine is inside that grip, so it lies in the palm as it is (worn so since b063). A long gun's
// magazine hangs ahead of the grip (the assault rifle's 4 world units ahead): drawn as it is, it would float in front of
// the hand. So a gun placed on its model has its magazine moved so that its bone's pivot lands where the pistol's
// magazine has its own (kLeftRef), plus `tune` (gunmodel.left_x / _y / _z, for every gun) [hypothesis: a magazine bone's
// pivot is at its top end, as on the 1911, the assault rifle and the tactical rifle; the first picture settles it].
constexpr float kLeftRef[3] = {0.33f, 0.0f, 0.77f};   // the 1911's magazine pivot (the head comment above)
void LeftOff(const float mag_pivot[3], bool hand_space, const float tune[3], float out[3]);

// The game's bone-to-world matrix: 16 floats, rows = the bone's axes in the world, row 3 = its position; a point of
// the model is a row vector, p' = p * M. Moving the bone's points by `off` in the model's space = adding off * M's 3x3
// to row 3.
void Move(float m[16], const float off[3]);
// Folds the bone away: every point lands on `at` (a world position).
void Fold(float m[16], const float at[3]);

// 2026-12-28 (DRK-039, the app's gun shapes, vr_spheres.cpp): where one bone of the drawn gun is and which way it is
// turned, in the gun's OWN space (the item matrix's axes: x the barrel, y the side, z up; world units), so a shape made
// on the slide rides the slide. `there` is false for a bone folded away (the magazine while it is out of the gun).
struct PartPose {
  bool there = false;
  float at[3] = {0.0f, 0.0f, 0.0f};                                    // the bone's pivot as drawn
  float ax[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};                  // the bone's own axes x, y, z (unit)
};
PartPose PoseOf(const float item[16], const float bone[16], const float pivot[3]);

}  // namespace dkgm
