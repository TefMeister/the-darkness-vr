// See vr_gun_table.h. The numbers: staging/the-darkness-vr/gun-model-2026-12-07/ (survey-out.txt, slices.py's output in
// the note modding-notes/2026-12-07-every-gun-gets-its-grip-zones.md) [measured 2026-12-07, static].
#include "vr_gun_table.h"

#include <cmath>
#include <cstring>

namespace dkgt {

namespace {

constexpr float kPivotSlack = 0.25f;          // the running game's pivots may sit this far from the file's (the pistol's did not move at all)
constexpr float kGripR = 6.0f;                // a long gun's front grip: how near the fore-end line the left hand catches (dktwo's reach)
constexpr float kSmallR = 3.5f;               // a small part (a bolt, a cocking handle, a magazine): the pistol slide's reach
constexpr float kPumpR = 5.0f;

// {on, live, at, r, label}
constexpr ZoneDef kOff = {false, false, {0, 0, 0}, 0, ""};
constexpr ZoneDef kHandLive(const char* label) { return ZoneDef{true, true, {0, 0, 0}, 0, label}; }

// THE MOVING PARTS (the last braces of each row, 2026-12-23): the bones from the boxes and pivots of survey-out.txt [measured
// 2026-12-07, static]. On four models (SO2, SMG, combat shotgun, WW1 rifle) the file's bone table is numbered otherwise than
// the skeleton, so the part was matched to the skeleton bone whose PIVOT sits in its box [inferred-static 2026-12-23].
constexpr float kDown[3] = {0.0f, 0.0f, -1.0f};                                 // straight out of the bottom
constexpr float kLean[3] = {-0.18f, 0.0f, -0.98f};                              // down a leaning pistol grip
// the revolver's six rounds, bones 6 to 11, each its pivot at its back end [measured 2026-12-28, static; engine-research/2026-12-28-reader-shells-and-clips-in-the-hand.md]
constexpr Parts kSixRounds = {-1, -1, {0.0f, 0.0f, -1.0f}, 0.0f, 6, 6};
constexpr Parts Moving(int rack, int magazine, const float (&down)[3], float len) { return Parts{rack, magazine, {down[0], down[1], down[2]}, len}; }

const Gun kGuns[] = {
    // ---- the magazine pistols: the slide and the magazine around the right hand (dkparts' spots), live as before. NO
    // front grip: Tefa 2026-12-07 "switch to village way please" (Village 2026-10-30: "for pistols ... left hand actually
    // grips the mag itself"): the support hand holds the magazine (the well zone, which catches an empty hand while the
    // gun holds its magazine, DRK-025) ----
    // gun_1911: bone 2 the slide (x -0.86..6.00), bone 4 the magazine (z down to -3.03); the one the 2026-12-02 parts are built for
    {"gun_1911.xmd", "the pistol (1911)", kPistol, 5, {2, 4}, {{1.89f, 0, 1.06f}, {0.33f, 0, 0.77f}}, true,
     {kOff, kHandLive("slide"), kHandLive("magazine")}, {0, 0}, Moving(2, 4, kLean, 4.3f), kLoadMagazine, "magazine"},
    // gun_50cal: bone 3 the slide (x -1.52..5.10, z 0.72..2.25), bone 4 the magazine (z down to -3.12), bone 2 the hammer
    {"gun_50cal.xmd", "the .50 pistol", kPistol, 5, {3, 4}, {{1.15f, 0, 1.60f}, {0.32f, 0, 1.31f}}, true,
     {kOff, kHandLive("slide"), kHandLive("magazine")}, {0, 0}, Moving(3, 4, kLean, 4.4f), kLoadMagazine, "magazine"},
    // gun_so2: the slide (x -1.17..4.25, z 0.42..1.58, pivot 1.42 / 1.13), the magazine (z down to -2.69, pivot 0.32 / 0.77)
    {"gun_so2.xmd", "the SO2 pistol", kPistol, 4, {2, 3}, {{1.42f, 0, 1.13f}, {0.32f, 0, 0.77f}}, true,
     {kOff, kHandLive("slide"), kHandLive("magazine")}, {0, 0}, Moving(2, 3, kLean, 3.5f), kLoadMagazine, "magazine"},
    // ---- guns held like a pistol with no slide or magazine to work: the grip handle only (RE8: revolvers) ----
    // gun_revolver_01..03 (14 bones, all three the same skeleton): bone 4 the cylinder (x 2.68..3.92), bone 5..11 its chambers
    {"gun_revolver_01.xmd", "the revolver", kRevolver, 14, {2, 3}, {{0.83f, 0, 1.21f}, {3.67f, 0.12f, 0.73f}}, true,
     // 2026-12-26 (DRK-069): rounds from the hip go in at the cylinder (a first guess around the right hand: ahead of the
     // hammer, on the barrel's line); nothing to rack
     {kHandLive("grip handle"), kOff, {true, true, {0.0f, -1.7f, 2.3f}, kSmallR, "cylinder"}}, {0, 0}, kSixRounds, kLoadRounds, "rounds"},
    // gun_mauser_01: bone 3 the bolt on top (x -0.17..3.86, z 1.50..2.17), bone 2 the hammer; the magazine is fixed
    {"gun_mauser_01.xmd", "the Mauser pistol", kBoltPistol, 4, {2, 3}, {{-0.09f, 0, 0.86f}, {-0.02f, 0, 1.82f}}, true,
     // 2026-12-26 (DRK-069): the bolt on top takes the hand at the pistols' slide spot and racks; a clip from the hip goes
     // in from above, just ahead of it (a first guess)
     {kHandLive("grip handle"), kHandLive("bolt"), {true, true, {0.0f, -1.0f, 3.2f}, kSmallR, "clip"}}, {0, 0},
     Moving(3, -1, kDown, 0.0f), kLoadRounds, "clip"},
    // ---- placed on the model ----
    // smg: the magazine inside the grip (x -0.61..0.43, down to z -6.42), a bolt on top with its knob out to the side
    // (x -0.61..2.55, y to 1.00, z 0.95..1.79), something hanging under the front (x 2.3..4.3, down to z -2.47): the
    // front grip. The game dual-wields it; with one gun it is held like a pistol, the left hand on that front grip.
    {"smg.xmd", "the SMG", kSmg, 4, {2, 3}, {{2.24f, 0, 2.28f}, {-0.06f, 0, 1.43f}}, false,
     {{true, true, {3.4f, 0, -1.4f}, kSmallR, "front grip"},
      {true, true, {1.9f, 1.0f, 1.5f}, kSmallR, "bolt"},
      {true, true, {-0.1f, 0, -5.6f}, kSmallR, "magazine"}},
     // 2026-12-22 (Tefa: "two hands like the rifles"): its front grip is the short fore-end the left hand aims from
     {2.8f, 4.0f}, Moving(2, 3, kDown, 7.4f), kLoadMagazine, "magazine"},
    // shg_combat: bone 3 the pump on the tube (x 9.25..17.85, z -0.15..2.19, pivot 11.79 / 0.76); the barrel above it (z
    // 2.8..4.0); a loading port under the receiver (x 4.1..6.2, z 0.6). RE8: the pump IS the front grip.
    {"shg_combat.xmd", "the combat shotgun", kPumpShotgun, 5, {2, 3}, {{5.73f, 0, 1.86f}, {11.79f, 0, 0.76f}}, false,
     {{true, true, {13.0f, 0, 0.9f}, kGripR, "pump"},
      {false, false, {13.0f, 0, 0.9f}, kPumpR, "pump stroke"},
      {true, true, {5.1f, 0, 0.0f}, kSmallR, "loading port"}},
     {9.5f, 17.0f}, Moving(3, -1, kDown, 0.0f), kLoadRounds, "shells"},   // the pump; bone 2 the ejection cover, bone 4 the loading port's flap
    // shg_riot (64 rounds): bone 2 a drum under the receiver (x 2.17..5.68, as wide as the gun +-2.38), bone 1 a small
    // handle out to the side (x 1.14..1.48, y to 1.74); the fore-end under the barrel x 9..17 (z 0..3.2)
    {"shg_riot.xmd", "the riot shotgun", kDrumShotgun, 3, {1, 2}, {{1.28f, 0, 1.59f}, {4.01f, 0, 0.83f}}, false,
     {{true, true, {12.5f, 0, 1.6f}, kGripR, "front grip"},
      {true, true, {1.3f, 1.2f, 1.6f}, kSmallR, "cocking handle"},
      {true, true, {4.3f, 0, -1.0f}, kPumpR, "drum"}},
     {9.0f, 16.0f}, Moving(1, 2, kDown, 4.7f), kLoadMagazine, "drum"},
    // ass_automatic: bone 2 the magazine (x 3.42..8.03, down to z -5.14), bone 3 the cocking handle on one side
    // (x 3.75..6.38, y -1.29..-0.18, z 1.87..2.60); the fore-end x 9.2..15 (z 0.8..2.9)
    {"ass_automatic.xmd", "the assault rifle", kRifle, 4, {2, 3}, {{4.13f, 0, 1.16f}, {6.27f, 0, 2.01f}}, false,
     {{true, true, {12.3f, 0, 1.8f}, kGripR, "front grip"},
      {true, true, {5.7f, -0.9f, 2.1f}, kSmallR, "cocking handle"},
      {true, true, {5.6f, 0, -2.0f}, kSmallR, "magazine"}},
     {9.5f, 15.0f}, Moving(3, 2, kDown, 6.5f), kLoadMagazine, "magazine"},
    // ass_tactical: bone 2 the magazine (x 2.58..4.69, down to z -2.39), bone 3 a handle on top at the back (x -1.04..2.33,
    // z 2.45..2.84); the fore-end x 9..12 (z 0.8..2.8)
    {"ass_tactical.xmd", "the tactical rifle", kRifle, 4, {2, 3}, {{3.66f, 0, 1.90f}, {-0.86f, 0, 2.63f}}, false,
     {{true, true, {10.3f, 0, 1.8f}, kGripR, "front grip"},
      {true, true, {-0.2f, 0, 2.65f}, kSmallR, "charging handle"},
      {true, true, {3.4f, 0, -1.0f}, kSmallR, "magazine"}},
     {9.0f, 13.0f}, Moving(3, 2, kDown, 4.3f), kLoadMagazine, "magazine"},
    // ww1_rifle_01 (the Otherworld rifle): one moving part, the bolt with its handle to one side (x 0.30..5.52,
    // y -1.00..0.28, z 1.06..2.53); the fore-end x 9..17 (z 0.4..2.7); loaded from the top, no magazine part
    {"ww1_rifle_01.xmd", "the WW1 rifle", kBoltRifle, 3, {2, -1}, {{1.44f, 0, 2.23f}, {0, 0, 0}}, false,
     {{true, true, {10.5f, 0, 1.5f}, kGripR, "front grip"},
      {true, true, {0.8f, -0.9f, 1.5f}, kSmallR, "bolt"},
      // 2026-12-26 (DRK-069): a clip from the hip goes in from the top, over the open bolt (a first guess from the bolt's box)
      {true, true, {3.5f, 0, 2.8f}, kSmallR, "clip"}},
     {8.5f, 17.5f}, Moving(2, -1, kDown, 0.0f), kLoadRounds, "clip"},
};
constexpr int kCount = static_cast<int>(sizeof(kGuns) / sizeof(kGuns[0]));

struct FireKey { float frame, back; };
constexpr int kFireKeys = 9;
struct FireCurve { const char* file; int n; FireKey key[kFireKeys]; float lead; bool ours; };   // lead: frames the game is ahead of the port's
const FireCurve kFire[] = {
    {"gun_1911.xmd", 9, {{0, 0}, {2.7f, 0}, {4, 0.06f}, {5.3f, 0.60f}, {6.7f, 1.53f}, {8, 1.39f}, {13.3f, 0.18f}, {14.7f, 0.04f}, {16, 0}}, 3.0f, false},
    {"gun_50cal.xmd", 8, {{0, 0}, {4, 0}, {8, 0.36f}, {12, 1.93f}, {14, 2.29f}, {20, 1.13f}, {22, 0.53f}, {24, 0}}, 3.1f, false},
    {"gun_so2.xmd", 5, {{0, 0}, {2, 0.82f}, {4, 1.00f}, {6, 0.31f}, {8, 0}}, 4.1f, false},
    {"smg.xmd", 3, {{0, 0}, {2, 2.25f}, {4, 0}}, 1.0f, false},
    {"ass_automatic.xmd", 3, {{0, 0}, {8.1f, 2.13f}, {14.4f, 0}}, 3.8f, false},
    {"ass_tactical.xmd", 3, {{0, 0}, {32.5f, 2.13f}, {57.5f, 0}}, 4.2f, false},
    {"shg_riot.xmd", 7, {{0, 0}, {2, 0.81f}, {4, 1.63f}, {6, 2.00f}, {8, 1.63f}, {10, 0.81f}, {12, 0}}, 2.5f, false},
    {"ww1_rifle_01.xmd", 8, {{0, 0}, {62, 0}, {64, 0.56f}, {68, 1.68f}, {70, 2.24f}, {72, 1.68f}, {76, 0.56f}, {78, 0}}, 3.0f, false},
    {"gun_mauser_01.xmd", 4, {{0, 0}, {2, 1.6f}, {3, 1.6f}, {6, 0}}, 0.0f, true},
};
const FireCurve* CurveOf(int gun) {
  if (gun < 0 || gun >= Count()) return nullptr;
  for (const FireCurve& c : kFire)
    if (std::strcmp(c.file, At(gun).file) == 0) return &c;
  return nullptr;
}

float Dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

}  // namespace

const char* KindName(int kind) {
  switch (kind) {
    case kPistol: return "pistol";
    case kRevolver: return "revolver";
    case kBoltPistol: return "bolt pistol";
    case kSmg: return "SMG";
    case kPumpShotgun: return "pump shotgun";
    case kDrumShotgun: return "drum shotgun";
    case kRifle: return "rifle";
    case kBoltRifle: return "bolt rifle";
    default: return "unknown";
  }
}

Load LoadOf(int gun) { return gun >= 0 && gun < Count() ? At(gun).load : kLoadNone; }

bool HandLoaded(int gun) {
  if (gun < 0 || gun >= Count()) return false;
  const Gun& g = At(gun);
  if (g.load == kLoadNone || !g.zone[2].live) return false;
  return g.load == kLoadRounds || g.parts.magazine >= 0;   // a magazine gun has a magazine that comes out
}

bool PumpRacks(int gun) { return gun >= 0 && gun < Count() && At(gun).kind == kPumpShotgun && At(gun).zone[0].live && At(gun).parts.rack >= 0; }

bool RackLive(int gun) {
  if (gun < 0 || gun >= Count()) return false;
  return (At(gun).zone[1].live && At(gun).parts.rack >= 0) || PumpRacks(gun);
}

float FireFrames(int gun) {
  const FireCurve* c = CurveOf(gun);
  return c != nullptr ? c->key[c->n - 1].frame - c->lead : 0.0f;
}
bool FireIsOurs(int gun) {
  const FireCurve* c = CurveOf(gun);
  return c != nullptr && c->ours;
}
float FireBack(int gun, float frame) {
  const FireCurve* c = CurveOf(gun);
  if (c == nullptr || !(frame >= 0.0f)) return 0.0f;
  frame += c->lead;
  for (int i = 1; i < c->n; ++i) {
    const FireKey &a = c->key[i - 1], &b = c->key[i];
    if (frame <= b.frame) return a.back + (b.back - a.back) * (frame - a.frame) / (b.frame - a.frame);
  }
  return 0.0f;
}

int Count() { return kCount; }
const Gun& At(int i) { return kGuns[i]; }

int Find(int nodes, const float pivots[][3]) {
  for (int i = 0; i < kCount; ++i) {
    const Gun& g = kGuns[i];
    if (g.nodes != nodes) continue;
    bool fits = true;
    for (int k = 0; k < 2 && fits; ++k) {
      const int b = g.pivot_bone[k];
      if (b < 0) continue;
      if (b >= nodes) { fits = false; break; }
      for (int a = 0; a < 3; ++a)
        if (!(std::fabs(pivots[b][a] - g.pivot[k][a]) <= kPivotSlack)) fits = false;
    }
    if (fits) return i;
  }
  return -1;
}

void Learn(Rel* rel, const float item[16], const float right_pt[3], const float right_ax[3][3]) {
  float axis[3][3], org[3];
  float len = 0.0f;
  for (int a = 0; a < 3; ++a) {
    const float l = std::sqrt(item[4 * a] * item[4 * a] + item[4 * a + 1] * item[4 * a + 1] + item[4 * a + 2] * item[4 * a + 2]);
    len += l / 3.0f;
    for (int i = 0; i < 3; ++i) axis[a][i] = l > 1e-6f ? item[4 * a + i] / l : 0.0f;
  }
  for (int i = 0; i < 3; ++i) org[i] = item[12 + i] - right_pt[i];
  const float w = rel->samples == 0 ? 1.0f : kRelBlend;
  for (int k = 0; k < 3; ++k) {
    for (int a = 0; a < 3; ++a) rel->rot[k][a] += w * (Dot(axis[a], right_ax[k]) - rel->rot[k][a]);
    rel->t[k] += w * (Dot(org, right_ax[k]) - rel->t[k]);
  }
  rel->scale += w * (len - rel->scale);
  ++rel->samples;
}

bool Sane(const Rel& rel) {
  if (rel.samples <= 0) return false;
  const float far2 = rel.t[0] * rel.t[0] + rel.t[1] * rel.t[1] + rel.t[2] * rel.t[2];
  return far2 <= kRelFar * kRelFar && rel.rot[1][0] <= -kRelBarrel && std::fabs(rel.scale - 1.0f) < 0.2f;
}

void ToHand(const Rel& rel, const float p[3], float spot[3]) {
  for (int k = 0; k < 3; ++k) spot[k] = rel.rot[k][0] * p[0] + rel.rot[k][1] * p[1] + rel.rot[k][2] * p[2] + rel.t[k];
}

bool ForeRange(const Gun& g, const Rel& rel, float* back_min, float* back_max) {
  if (g.fore_x[1] <= g.fore_x[0]) return false;
  float a[3] = {g.fore_x[0], g.zone[0].at[1], g.zone[0].at[2]}, b[3] = {g.fore_x[1], g.zone[0].at[1], g.zone[0].at[2]};
  float sa[3], sb[3];
  ToHand(rel, a, sa);
  ToHand(rel, b, sb);
  *back_min = sa[1] < sb[1] ? sa[1] : sb[1];
  *back_max = sa[1] < sb[1] ? sb[1] : sa[1];
  return true;
}

void LineUp(const Rel& rel, const float o_used[3][3], float o_out[3][3]) {
  float ot[3][3];   // O_used * rot
  for (int h = 0; h < 3; ++h)
    for (int a = 0; a < 3; ++a) ot[h][a] = o_used[h][0] * rel.rot[0][a] + o_used[h][1] * rel.rot[1][a] + o_used[h][2] * rel.rot[2][a];
  for (int h = 0; h < 3; ++h)
    for (int j = 0; j < 3; ++j) o_out[h][j] = ot[h][0] * kAligned[0][j] + ot[h][1] * kAligned[1][j] + ot[h][2] * kAligned[2][j];
}

}  // namespace dkgt
