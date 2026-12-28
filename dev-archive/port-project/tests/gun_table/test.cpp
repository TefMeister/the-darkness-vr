// Tests for vr_gun_table.cpp (2026-12-07, DRK-027). See README.txt.
#include <cmath>
#include <cstdio>
#include <string>
#include <cstring>

#include "../../src/vr_gun_table.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
bool Near(float a, float b, float tol) { return std::fabs(a - b) <= tol; }

// a skeleton's pivots with only the table's two telling bones set (the rest 0, as the game's root bones are)
int FindOwn(const dkgt::Gun& g, float shift = 0.0f) {
  float piv[dkgt::kMaxNodes][3] = {};
  for (int k = 0; k < 2; ++k)
    if (g.pivot_bone[k] >= 0)
      for (int a = 0; a < 3; ++a) piv[g.pivot_bone[k]][a] = g.pivot[k][a] + shift;
  return dkgt::Find(g.nodes, piv);
}

// an item matrix for a model whose axes are given in the controller's axes (rows right, back, up of `ax`), its origin
// `t` in the controller's axes, the controller at `pt`
void Item(const float pt[3], const float ax[3][3], const float model_in_ctl[3][3], const float t[3], float scale, float m[16]) {
  std::memset(m, 0, 16 * sizeof(float));
  for (int a = 0; a < 3; ++a)
    for (int i = 0; i < 3; ++i) {
      float v = 0.0f;
      for (int k = 0; k < 3; ++k) v += model_in_ctl[a][k] * ax[k][i];
      m[4 * a + i] = scale * v;
    }
  for (int i = 0; i < 3; ++i) m[12 + i] = pt[i] + t[0] * ax[0][i] + t[1] * ax[1][i] + t[2] * ax[2][i];
  m[15] = 1.0f;
}
}  // namespace

int main() {
  std::printf("the table\n");
  bool every_found = true, grips_live = true, long_ranges = true;
  for (int i = 0; i < dkgt::Count(); ++i) {
    const dkgt::Gun& g = dkgt::At(i);
    every_found = every_found && FindOwn(g) == i;
    // 2026-12-07 (Tefa: "switch to village way please"): magazine pistols have no front grip, the magazine is the hold
    grips_live = grips_live && (g.kind == dkgt::kPistol ? (!g.zone[0].on && g.zone[2].live) : (g.zone[0].on && g.zone[0].live));
    if (g.fore_x[1] > g.fore_x[0])
      long_ranges = long_ranges && g.zone[0].at[0] >= g.fore_x[0] && g.zone[0].at[0] <= g.fore_x[1];
  }
  Check(every_found, "every gun is found from its own skeleton, and as itself (no two alike)");
  Check(grips_live, "every gun has a live front grip / grip handle, the magazine pistols the magazine instead (Village's way)");
  Check(long_ranges, "a long gun's front grip sits inside its fore-end range");
  Check(FindOwn(dkgt::At(0), 0.2f) == 0, "pivots 0.2 off still find the pistol");
  Check(FindOwn(dkgt::At(0), 0.4f) == -1, "pivots 0.4 off do not");
  {
    float piv[dkgt::kMaxNodes][3] = {};
    Check(dkgt::Find(5, piv) == -1, "a 5-bone skeleton with nothing where a gun has its parts: none");
    Check(dkgt::Find(7, piv) == -1, "a bone count no gun has: none");
  }
  bool pistols_as_before = true;
  for (int i = 0; i < dkgt::Count(); ++i) {
    const dkgt::Gun& g = dkgt::At(i);
    if (g.kind == dkgt::kPistol)
      pistols_as_before = pistols_as_before && g.hand_space && g.zone[1].live && g.zone[2].live;
  }
  Check(pistols_as_before, "the magazine pistols keep the worn spots and their live slide and well");
  bool rev = false;
  for (int i = 0; i < dkgt::Count(); ++i)
    if (dkgt::At(i).kind == dkgt::kRevolver) rev = !dkgt::At(i).zone[1].on && dkgt::At(i).zone[2].live && dkgt::At(i).load == dkgt::kLoadRounds;
  Check(rev, "the revolver: a grip handle, no slide, rounds in at the cylinder (2026-12-26)");
  // 2026-12-22 (Tefa: "switch them on"; the SMG "two hands like the rifles")
  bool handles_live = true, smg_range = false;
  for (int i = 0; i < dkgt::Count(); ++i) {
    const dkgt::Gun& g = dkgt::At(i);
    if (g.hand_space) continue;
    for (int z = 1; z < dkgt::kZones; ++z) handles_live = handles_live && (!g.zone[z].on || g.zone[z].live);
    if (g.kind == dkgt::kSmg) smg_range = g.fore_x[1] > g.fore_x[0];
  }
  Check(handles_live, "every gun placed on its model: each zone it has is live (handle, bolt, magazine, drum, port)");
  Check(smg_range, "the SMG has a fore-end range: it is aimed from both hands");
  int pump = -1;
  for (int i = 0; i < dkgt::Count(); ++i)
    if (dkgt::At(i).kind == dkgt::kPumpShotgun) pump = i;
  Check(pump >= 0 && std::strcmp(dkgt::At(pump).zone[0].label, "pump") == 0 && !dkgt::At(pump).zone[1].on,
        "the pump shotgun: the pump IS the front grip, no second zone on it (RE8 2026-11-01)");

  std::printf("where the model sits in the hand\n");
  const float pt[3] = {100.0f, -40.0f, 25.0f};
  const float s = std::sqrt(0.5f);
  const float ax[3][3] = {{s, s, 0}, {-s, s, 0}, {0, 0, 1}};          // the controller turned 45 degrees about up
  const float model_in_ctl[3][3] = {{0, -1, 0}, {-1, 0, 0}, {0, 0, 1}};   // x = ahead (-back), y = the gun's left (-right), z = up
  const float t[3] = {0.3f, -0.5f, -1.2f};
  float m[16];
  Item(pt, ax, model_in_ctl, t, 1.0f, m);
  dkgt::Rel rel;
  dkgt::Learn(&rel, m, pt, ax);
  Check(rel.samples == 1 && Near(rel.t[0], 0.3f, 1e-4f) && Near(rel.t[1], -0.5f, 1e-4f) && Near(rel.t[2], -1.2f, 1e-4f),
        "the first sample is taken whole: the origin in the controller's axes");
  Check(Near(rel.rot[1][0], -1.0f, 1e-4f) && Near(rel.rot[0][1], -1.0f, 1e-4f) && Near(rel.rot[2][2], 1.0f, 1e-4f),
        "and the model's axes along the controller's");
  Check(dkgt::Sane(rel), "a gun at the grip, barrel ahead: sane");
  float spot[3];
  const float fore[3] = {12.3f, 0.0f, 1.8f};
  dkgt::ToHand(rel, fore, spot);
  Check(Near(spot[0], 0.3f, 1e-4f) && Near(spot[1], -0.5f - 12.3f, 1e-4f) && Near(spot[2], -1.2f + 1.8f, 1e-4f),
        "the assault rifle's front grip: 12.3 ahead, 1.8 up from the model's origin");
  const float side[3] = {0.0f, 1.0f, 0.0f};
  dkgt::ToHand(rel, side, spot);
  Check(Near(spot[0], 0.3f - 1.0f, 1e-4f), "the model's +y is the controller's -right here");
  float bmin = 0, bmax = 0;
  int rifle = -1;
  for (int i = 0; i < dkgt::Count(); ++i)
    if (std::strcmp(dkgt::At(i).file, "ass_automatic.xmd") == 0) rifle = i;
  Check(rifle >= 0 && dkgt::ForeRange(dkgt::At(rifle), rel, &bmin, &bmax) && Near(bmin, -0.5f - 15.0f, 1e-4f) &&
            Near(bmax, -0.5f - 9.5f, 1e-4f),
        "its fore-end range in the controller's back coordinate (15 and 9.5 ahead)");
  Check(!dkgt::ForeRange(dkgt::At(0), rel, &bmin, &bmax), "the pistol has no fore-end range");

  const float t2[3] = {0.5f, -0.5f, -1.2f};
  Item(pt, ax, model_in_ctl, t2, 1.0f, m);
  dkgt::Learn(&rel, m, pt, ax);
  Check(Near(rel.t[0], 0.3f + dkgt::kRelBlend * 0.2f, 1e-4f) && rel.samples == 2, "a later sample moves it by kRelBlend");

  dkgt::Rel far;
  const float tf[3] = {0.0f, -20.0f, 0.0f};
  Item(pt, ax, model_in_ctl, tf, 1.0f, m);
  dkgt::Learn(&far, m, pt, ax);
  Check(!dkgt::Sane(far), "an origin 20 units away: not a gun in this hand");
  dkgt::Rel back;
  const float rev_ctl[3][3] = {{0, 1, 0}, {1, 0, 0}, {0, 0, 1}};   // barrel toward the player
  Item(pt, ax, rev_ctl, t, 1.0f, m);
  dkgt::Learn(&back, m, pt, ax);
  Check(!dkgt::Sane(back), "a barrel pointing back at the player: not sane");
  dkgt::Rel big;
  Item(pt, ax, model_in_ctl, t, 2.0f, m);
  dkgt::Learn(&big, m, pt, ax);
  Check(!dkgt::Sane(big) && Near(big.scale, 2.0f, 1e-3f) && Near(big.rot[1][0], -1.0f, 1e-4f),
        "a scaled item matrix: the axes still unit, the scale kept and not sane");
  Check(!dkgt::Sane(dkgt::Rel{}), "nothing learned: not sane");
  Check(std::strcmp(dkgt::KindName(dkgt::kDrumShotgun), "drum shotgun") == 0, "kind names");

  std::printf("the gun's own hand pose (port b080)\n");
  {
    // the place measured live 2026-12-07 for the shotguns (model axes in the controller's right, back, up)
    const float seen[3][3] = {{0.56f, -0.83f, 0.0f}, {-0.55f, -0.37f, -0.75f}, {-0.62f, -0.42f, 0.66f}};
    // an empty-hands pose: 25 degrees about the controller's up, then 10 about its right
    const float cy = std::cos(0.436f), sy = std::sin(0.436f), cx = std::cos(0.175f), sx = std::sin(0.175f);
    const float o_used[3][3] = {{cy, sy * cx, sy * sx}, {-sy, cy * cx, cy * sx}, {0.0f, -sx, cx}};
    const float pt[3] = {10.0f, 20.0f, 30.0f};
    const float ax[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    const float t[3] = {-1.2f, -2.3f, -3.9f};
    float item[16];
    Item(pt, ax, seen, t, 1.0f, item);
    dkgt::Rel rel;
    for (int i = 0; i < 40; ++i) dkgt::Learn(&rel, item, pt, ax);
    float o2[3][3];
    dkgt::LineUp(rel, o_used, o2);
    // A = seen * o_used^T (the game's hold); the gun under the new pose = A * o2 must be kAligned
    float a[3][3], g[3][3];
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) a[i][j] = seen[i][0] * o_used[j][0] + seen[i][1] * o_used[j][1] + seen[i][2] * o_used[j][2];
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) g[i][j] = a[i][0] * o2[0][j] + a[i][1] * o2[1][j] + a[i][2] * o2[2][j];
    bool aligned = true, ortho = true;
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) {
        if (!Near(g[i][j], dkgt::kAligned[i][j], 0.03f)) aligned = false;
        const float d = o2[i][0] * o2[j][0] + o2[i][1] * o2[j][1] + o2[i][2] * o2[j][2];
        if (!Near(d, i == j ? 1.0f : 0.0f, 0.03f)) ortho = false;
      }
    Check(aligned, "the shotgun under its own pose: barrel along the controller's line, upright");
    Check(ortho, "its pose is a turn (rows unit length, square to each other)");
    // the same pose whatever the empty hands' pose was: O' = A^T * kAligned
    const float id[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    dkgt::Rel rel2;
    float item2[16], o3[3][3];
    Item(pt, ax, a, t, 1.0f, item2);   // what rel reads with the identity pose: A itself
    for (int i = 0; i < 40; ++i) dkgt::Learn(&rel2, item2, pt, ax);
    dkgt::LineUp(rel2, id, o3);
    bool same = true;
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j)
        if (!Near(o3[i][j], o2[i][j], 0.03f)) same = false;
    Check(same, "the gun's pose does not depend on the empty hands' pose it was measured under");
  }
  {   // 2026-12-23 (b093): every gun's moving parts
    std::printf("the moving parts\n");
    bool range = true, slide_zone = true, well_zone = true, way = true, pivots = true;
    for (int i = 0; i < dkgt::Count(); ++i) {
      const dkgt::Gun& g = dkgt::At(i);
      const dkgt::Parts& p = g.parts;
      if (p.rack >= g.nodes || p.magazine >= g.nodes || p.rack == 0 || p.magazine == 0 || (p.rack >= 0 && p.rack == p.magazine)) range = false;
      if (g.zone[1].live && p.rack < 0) slide_zone = false;
      if (g.zone[2].live && g.kind == dkgt::kPistol && p.magazine < 0) well_zone = false;
      const float len = std::sqrt(p.mag_down[0] * p.mag_down[0] + p.mag_down[1] * p.mag_down[1] + p.mag_down[2] * p.mag_down[2]);
      if (p.magazine >= 0 && (!Near(len, 1.0f, 0.01f) || p.mag_len < 2.0f || p.mag_down[2] > -0.9f)) way = false;
      if (g.kind == dkgt::kPistol && p.rack >= 0 && (p.rack != g.pivot_bone[0] || p.magazine != g.pivot_bone[1])) pivots = false;
      std::printf("  %-18s bones %2d  pulled %2d  magazine %2d  %.1f long\n", g.name, g.nodes, p.rack, p.magazine, p.mag_len);
    }
    Check(range, "every part is a bone of its gun, never the root, never the same bone twice");
    Check(slide_zone, "every gun whose slide / handle zone takes the hand has the part that moves");
    Check(well_zone, "every pistol whose magazine zone takes the hand has a magazine that moves");
    Check(way, "every magazine's way out points down, one unit long, and is longer than 2 units");
    Check(pivots, "the pistols' parts are the bones whose pivots tell the gun");
    int ours = 0, mags = 0, loose = 0;
    bool right = true, racks = true;
    for (int i = 0; i < dkgt::Count(); ++i) {
      const dkgt::Gun& g = dkgt::At(i);
      if (!dkgt::HandLoaded(i)) continue;
      ++ours;
      if (g.load == dkgt::kLoadMagazine) { ++mags; if (g.parts.magazine < 0 || !g.zone[2].live) right = false; }
      if (g.load == dkgt::kLoadRounds) { ++loose; if (!g.zone[2].live || g.ammo == nullptr) right = false; }
      if (g.kind == dkgt::kRevolver && dkgt::RackLive(i)) racks = false;
      if (g.kind != dkgt::kRevolver && !dkgt::RackLive(i)) racks = false;
      if (dkgt::PumpRacks(i) != (g.kind == dkgt::kPumpShotgun)) racks = false;
    }
    Check(ours == dkgt::Count() && right, "our hand reload covers every gun of the table (2026-12-26, DRK-069)");
    Check(mags == 7 && loose == 4, "seven magazine guns (B ejects), four loaded with loose ammunition");
    Check(racks, "every gun but the revolver can be racked by hand; only the combat shotgun by its pump");
    Check(!dkgt::HandLoaded(-1) && !dkgt::HandLoaded(dkgt::Count()), "and no gun outside the table");
  }
  {  // 2026-12-28: the slide on a shot, the game's own fire curves
    int colt = -1, pump = -1, mauser = -1, smg = -1, moving = 0;
    bool home = true;
    for (int i = 0; i < dkgt::Count(); ++i) {
      const std::string f = dkgt::At(i).file;
      if (f == "gun_1911.xmd") colt = i;
      if (f == "shg_combat.xmd") pump = i;
      if (f == "gun_mauser_01.xmd") mauser = i;
      if (f == "smg.xmd") smg = i;
      const float n = dkgt::FireFrames(i);
      moving += n > 0.0f ? 1 : 0;
      home = home && dkgt::FireBack(i, 0.0f) < 1.2f && dkgt::FireBack(i, -1.0f) == 0.0f && std::fabs(dkgt::FireBack(i, n)) < 1e-3f && dkgt::FireBack(i, n + 5.0f) == 0.0f;
    }
    Check(moving == 9 && home, "nine guns' slides move on a shot, and are home again at the last frame");
    Check(std::fabs(dkgt::FireBack(colt, 3.7f) - 1.53f) < 1e-3f && std::fabs(dkgt::FireBack(colt, 3.0f) - 1.065f) < 1e-3f && dkgt::FireBack(colt, 0.0f) < 0.02f, "the 1911 is furthest at 3.7 of our frames (6.7 of its own), straight lines between");
    Check(std::fabs(dkgt::FireBack(smg, 1.0f) - 2.25f) < 1e-4f && dkgt::FireFrames(smg) == 3.0f, "the SMG's bolt is out and home in three frames");
    Check(dkgt::FireFrames(pump) == 0.0f && dkgt::FireBack(pump, 5.0f) == 0.0f, "the combat shotgun's pump does not move on a shot");
    Check(dkgt::FireIsOurs(mauser) && !dkgt::FireIsOurs(colt) && dkgt::FireFrames(-1) == 0.0f, "only the Mauser's is a curve of ours");
  }
  std::printf("PASSES=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
