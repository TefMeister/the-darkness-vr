// Tests for vr_gun_model_logic.cpp (2026-12-02). See README.txt.
#include <cmath>
#include <cstdio>

#include "../../src/vr_gun_model_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
bool Zero(const dkgm::Bone& b) { return !b.hide && b.off[0] == 0.0f && b.off[1] == 0.0f && b.off[2] == 0.0f; }
float Len(const float v[3]) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

// a point (row vector) through the game's kind of matrix: p' = p * M
void Through(const float m[16], const float p[3], float out[3]) {
  for (int c = 0; c < 3; ++c) out[c] = p[0] * m[c] + p[1] * m[4 + c] + p[2] * m[8 + c] + m[12 + c];
}
// a turned, moved matrix built by hand (not with the code under test): turn a about z, then b about x, then move
void Build(float a, float b, const float t[3], float m[16]) {
  const float ca = std::cos(a), sa = std::sin(a), cb = std::cos(b), sb = std::sin(b);
  const float r[3][3] = {{ca, sa * cb, sa * sb}, {-sa, ca * cb, ca * sb}, {0.0f, -sb, cb}};
  for (int i = 0; i < 3; ++i) {
    for (int c = 0; c < 3; ++c) m[4 * i + c] = r[i][c];
    m[4 * i + 3] = 0.0f;
  }
  m[12] = t[0]; m[13] = t[1]; m[14] = t[2]; m[15] = 1.0f;
}
dkgm::In Rest() {
  dkgm::In in{};
  in.mag_in_gun = true;
  in.drop_s = -1.0f;
  in.well_in = -1.0f;
  return in;
}
}  // namespace

int main() {
  using namespace dkgm;
  constexpr int kRack = 2, kMag = 4;   // the 1911's bones
  Settings s;

  // 1. the gun at rest is the game's own
  {
    const Out o = Step(Rest(), s);
    bool all = true;
    for (int b = 0; b < 5; ++b) all = all && Zero(BoneOf(o, false, b, kRack, kMag));
    Check(!o.right_changes && all && !o.left_draw, "at rest: nothing changed, no magazine in the left hand");
  }
  // 2. the slide
  {
    In in = Rest();
    in.slide_back = 1.2f;
    const Out o = Step(in, s);
    Check(o.right_changes && std::fabs(o.rack.off[0] + 1.2f) < 1e-6f && o.rack.off[2] == 0.0f,
          "the slide 1.2 back: bone 2 moved 1.2 along -x");
    Check(Zero(BoneOf(o, false, 0, kRack, kMag)) && Zero(BoneOf(o, false, 3, kRack, kMag)) && Zero(o.mag), "and nothing else moved");
  }
  // 3. the old magazine drops: it moves down the handle, faster and faster, then it is gone
  {
    In in = Rest();
    in.mag_in_gun = false;
    in.drop_s = 0.0f;
    Out o = Step(in, s);
    Check(o.right_changes && !o.mag.hide && Len(o.mag.off) == 0.0f, "the moment it lets go: still in place");
    in.drop_s = 0.1f;
    const float d1 = Len(Step(in, s).mag.off);
    in.drop_s = 0.2f;
    o = Step(in, s);
    const float d2 = Len(o.mag.off);
    Check(std::fabs(d1 - 0.5f * s.fall * 0.01f * Len(s.mag_down)) < 1e-3f && std::fabs(d2 - 4.0f * d1) < 1e-3f,
          "0.1 s: half of fall x t squared down; 0.2 s: four times as far");
    Check(o.mag.off[2] < 0.0f && o.mag.off[0] < 0.0f, "down and a little back, along the handle");
    in.drop_s = s.fall_s + 0.01f;
    o = Step(in, s);
    Check(o.mag.hide && o.right_changes, "after the fall: the well is empty (the magazine folded away)");
    in.drop_s = -1.0f;
    Check(Step(in, s).mag.hide, "no magazine and none falling: an empty well");
  }
  // 4. the new magazine: in the left hand, then half way in the well, then home
  {
    In in = Rest();
    in.mag_in_gun = false;
    in.drop_s = 5.0f;
    in.mag_in_hand = true;
    Out o = Step(in, s);
    Check(o.left_draw && BoneOf(o, true, 0, kRack, kMag).hide && BoneOf(o, true, kRack, kRack, kMag).hide && BoneOf(o, true, 3, kRack, kMag).hide && Zero(BoneOf(o, true, kMag, kRack, kMag)),
          "a magazine carried: the left-hand pistol drawn with all but its magazine folded away");
    Check(o.mag.hide, "and the right gun's well is empty");
    in.well_in = 0.0f;
    o = Step(in, s);
    Check(!o.left_draw, "docked on the well: the left-hand copy is not drawn");
    Check(!o.mag.hide && std::fabs(Len(o.mag.off) - s.mag_out * Len(s.mag_down)) < 1e-5f,
          "the gun's own magazine shows, sticking mag_out out of the well");
    in.well_in = 0.5f;
    Check(std::fabs(Len(Step(in, s).mag.off) - 0.5f * s.mag_out * Len(s.mag_down)) < 1e-5f, "pushed half: half as far out");
    in.well_in = 1.0f;
    in.mag_in_gun = true;
    in.mag_in_hand = false;
    o = Step(in, s);
    Check(Zero(o.mag) && !o.left_draw, "home: the magazine where the game has it");
  }
  // 5. the slide locked back with a magazine going in: both at once
  {
    In in = Rest();
    in.slide_back = 1.2f;
    in.mag_in_gun = false;
    in.mag_in_hand = true;
    in.well_in = 0.25f;
    const Out o = Step(in, s);
    Check(o.rack.off[0] < 0.0f && !o.mag.hide && Len(o.mag.off) > 0.0f, "slide back and magazine part in, together");
  }
  // 6. Move and Fold on the game's kind of matrix, against points pushed through by hand
  {
    const float t[3] = {120.0f, -40.0f, 65.0f};
    float m[16], moved[16];
    Build(0.7f, -0.4f, t, m);
    for (int i = 0; i < 16; ++i) moved[i] = m[i];
    const float off[3] = {-1.2f, 0.3f, 2.0f};
    Move(moved, off);
    float worst = 0.0f;
    const float pts[4][3] = {{0, 0, 0}, {6.0f, 0.5f, 1.7f}, {-1.9f, -0.4f, -3.0f}, {1.89f, 0.0f, 1.06f}};
    for (const auto& p : pts) {
      const float shifted[3] = {p[0] + off[0], p[1] + off[1], p[2] + off[2]};
      float a[3], b[3];
      Through(m, shifted, a);      // the point moved in the model, through the old matrix
      Through(moved, p, b);        // the point as it is, through the moved matrix
      for (int c = 0; c < 3; ++c) worst = std::fmax(worst, std::fabs(a[c] - b[c]));
    }
    std::printf("  Move: worst difference %.6f over 4 points\n", worst);
    Check(worst < 1e-3f, "Move = every point of the bone shifted in the model's own space");
    bool same_turn = true;
    for (int i = 0; i < 12; ++i) same_turn = same_turn && moved[i] == m[i];
    Check(same_turn, "Move leaves the bone's turn alone");
    const float at[3] = {5.0f, 6.0f, 7.0f};
    Fold(m, at);
    float worst_fold = 0.0f;
    for (const auto& p : pts) {
      float a[3];
      Through(m, p, a);
      for (int c = 0; c < 3; ++c) worst_fold = std::fmax(worst_fold, std::fabs(a[c] - at[c]));
    }
    Check(worst_fold == 0.0f, "Fold: every point of the bone lands on the one spot");
  }
  {   // 2026-12-22 (DRK-039 Moves): the app plays the magazine's pull
    std::printf("the app's magazine move\n");
    const Settings s;
    In in{};
    in.mag_in_gun = false;       // even with the reload saying the well is empty
    in.well_in = 0.5f;           // and a magazine half in by the reload's own count
    in.mag_move = true;
    in.mag_off[0] = -0.4f; in.mag_off[1] = 0.1f; in.mag_off[2] = -2.0f;
    Out o = Step(in, s);
    Check(o.right_changes && !o.mag.hide && o.mag.off[0] == -0.4f && o.mag.off[1] == 0.1f &&
              o.mag.off[2] == -2.0f,
          "the magazine is drawn where the move's frame puts it, whatever the reload says");
    Check(!o.left_draw && o.rack.off[0] == 0.0f && !BoneOf(o, false, 0, kRack, kMag).hide, "nothing else of the gun changes, no magazine in the left hand");
    in.mag_off[0] = in.mag_off[1] = in.mag_off[2] = 0.0f;
    in.mag_in_gun = true;
    in.well_in = -1.0f;
    o = Step(in, s);
    Check(!o.right_changes, "frame 0 (seated, no shift): the gun exactly as the game draws it");
    in.mag_move = false;
    in.mag_off[2] = -2.0f;
    o = Step(in, s);
    Check(!o.right_changes && o.mag.off[2] == 0.0f, "the move off: its numbers are not used");
  }
  {   // 2026-12-23 (b093): the same answer laid on other skeletons
    std::printf("which bone is which part\n");
    In in = Rest();
    in.slide_back = 1.0f;
    in.mag_move = true;
    in.mag_off[2] = -2.0f;
    const Out o = Step(in, s);
    int moved = 0;
    for (int b = 0; b < 4; ++b) moved += Zero(BoneOf(o, false, b, 2, 3)) ? 0 : 1;
    Check(moved == 2 && BoneOf(o, false, 2, 2, 3).off[0] == -1.0f && BoneOf(o, false, 3, 2, 3).off[2] == -2.0f, "the SO2 (slide 2, magazine 3 of 4 bones): those two and no other");
    moved = 0;
    for (int b = 0; b < 5; ++b) moved += Zero(BoneOf(o, false, b, 3, -1)) ? 0 : 1;
    Check(moved == 1 && BoneOf(o, false, 3, 3, -1).off[0] == -1.0f, "a pump gun with no magazine part: the pump alone");
    moved = 0;
    for (int b = 0; b < 14; ++b) moved += Zero(BoneOf(o, false, b, -1, -1)) ? 0 : 1;
    Check(moved == 0, "a revolver (no part of either kind): nothing");
    Settings other = s;
    other.mag_down[0] = 0.0f;
    other.mag_down[2] = -1.0f;
    In half = Rest();
    half.well_in = 0.0f;
    const Out d = Step(half, other);
    Check(d.mag.off[0] == 0.0f && std::fabs(d.mag.off[2] + s.mag_out) < 1e-6f, "the gun's own way out is the one used");
  }
  {   // 2026-12-28 (DRK-039): where a drawn part is, in the gun's own space
    std::printf("where a part of the drawn gun is, in the gun's own space\n");
    // the gun turned a quarter about z and put at (10, 20, 30): its barrel (x) points along the world's y
    const float item[16] = {0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1, 0, 10, 20, 30, 1};
    const float pivot[3] = {1.89f, 0.0f, 1.06f};
    auto near = [](float a, float b) { return std::fabs(a - b) < 1e-4f; };
    PartPose p = PoseOf(item, item, pivot);
    Check(p.there && near(p.at[0], 1.89f) && near(p.at[1], 0) && near(p.at[2], 1.06f) && near(p.ax[0][0], 1) && near(p.ax[2][2], 1), "a stiff gun: the part sits at its pivot, turned as the gun is");
    float slid[16];
    for (int i = 0; i < 16; ++i) slid[i] = item[i];
    const float back[3] = {-1.5f, 0.0f, 0.0f};
    Move(slid, back);
    p = PoseOf(item, slid, pivot);
    Check(p.there && near(p.at[0], 0.39f) && near(p.at[1], 0) && near(p.at[2], 1.06f), "a slide 1.5 back: 1.5 less along the barrel, wherever the gun points");
    float big_item[16], big_slid[16];
    for (int i = 0; i < 16; ++i) { big_item[i] = i < 12 ? item[i] * 1.2f : item[i]; big_slid[i] = i < 12 ? slid[i] * 1.2f : item[i] + 1.2f * (slid[i] - item[i]); }
    p = PoseOf(big_item, big_slid, pivot);
    Check(near(p.at[0], 0.39f) && near(p.at[2], 1.06f) && near(p.ax[1][1], 1), "a gun drawn 1.2 times as big gives the same numbers");
    const float roll[16] = {0, 1, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 10, 20, 30, 1};   // the bone turned a quarter about the barrel
    p = PoseOf(item, roll, pivot);
    Check(p.there && near(p.ax[0][0], 1) && near(p.ax[1][2], 1) && near(p.ax[2][1], -1), "a bolt turned about the barrel: its own up and side have turned, its line has not");
    float gone[16];
    for (int i = 0; i < 16; ++i) gone[i] = item[i];
    Fold(gone, &item[12]);
    Check(!PoseOf(item, gone, pivot).there, "a magazine folded away is not there");
  }
  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
