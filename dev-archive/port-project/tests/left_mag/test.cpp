// Tests for vr_left_mag_logic.h (2026-12-27, DRK-069) and the left magazine's place (vr_gun_model_logic.h, LeftOff).
// See README.txt.
#include <cmath>
#include <cstdio>

#include "../../src/vr_gun_model_logic.h"
#include "../../src/vr_left_mag_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}

constexpr unsigned kCd = 0x40001000u, kOtherCd = 0x40009000u;
constexpr unsigned short kRifle = 2447, kShotgun = 1021, kPistol = 124;

dklend::Fields RightGun(unsigned short model) {
  dklend::Fields a;
  a.f36 = 7;
  a.f38 = 3;
  a.f40 = 4;
  a.model = model;
  a.attach = 0;
  a.f54 = 1;
  a.bone = 22;
  a.f64 = 0x1234u;
  a.flags = 0x8;
  return a;
}
}  // namespace

int main() {
  using namespace dklend;
  const Fields empty;
  std::printf("lending\n");
  {
    State s;
    Fields b = empty;
    Act act = Step(&s, true, kCd, false, RightGun(kRifle), b);
    Check(!act.write && !s.lent, "no magazine in the hand: record B is left alone");
    act = Step(&s, false, kCd, true, RightGun(kRifle), b);
    Check(!act.write && !s.lent, "wanted, but asked at record B: too late for this draw, nothing written");
    act = Step(&s, true, kCd, true, RightGun(kRifle), b);
    Check(act.write && act.lent_now && s.lent, "wanted, at record A, the left hand empty: lent");
    Check(act.fields.model == kRifle && act.fields.bone == kLeftBone && act.fields.attach == kLeftAttach, "the rifle's model on the left hand's bone and attach point");
    Check(act.fields.f36 == 7 && act.fields.f38 == 3 && act.fields.f40 == 4 && act.fields.f54 == 1 && act.fields.f64 == 0x1234u, "the rest of what the drawer reads is the right gun's");
    Check((act.fields.flags & kFlagDrawn) != 0 && (act.fields.flags & kFlagHidden) == 0, "the flags byte lets the drawer through");
    b = act.fields;
    act = Step(&s, false, kCd, true, RightGun(kRifle), b);
    Check(!act.write && s.lent, "the drawer's question about record B the same draw: nothing more to do");
    act = Step(&s, true, kCd, true, RightGun(kRifle), b);
    Check(!act.write && s.lent, "the next draw, still wanted: not written twice");
  }
  std::printf("giving back\n");
  {
    State s;
    Fields stale = empty;
    stale.bone = 23;
    stale.attach = 1;
    stale.flags = 0x2;                  // what an emptied left hand may still hold
    Fields b = stale;
    Act act = Step(&s, true, kCd, true, RightGun(kRifle), b);
    b = act.fields;
    act = Step(&s, true, kCd, false, RightGun(kRifle), b);
    Check(act.write && act.restored && !s.lent && act.fields == stale, "the magazine pushed home: record B exactly as it stood");
    b = act.fields;
    act = Step(&s, true, kCd, false, RightGun(kRifle), b);
    Check(!act.write, "and nothing after that");
  }
  {
    State s;
    Fields b = empty;
    b = Step(&s, true, kCd, true, RightGun(kRifle), b).fields;
    const Act act = Step(&s, false, kCd, false, RightGun(kRifle), b);
    Check(act.write && act.restored && act.fields.model == 0, "the magazine gone between the two questions of one draw: given back at record B, so no whole gun is drawn");
  }
  {
    State s;
    Fields b = empty;
    b = Step(&s, true, kCd, true, RightGun(kRifle), b).fields;
    Fields game = RightGun(kPistol);
    game.bone = 23;
    game.attach = 1;
    const Act act = Step(&s, true, kCd, false, RightGun(kPistol), game);
    Check(!act.write && act.taken && !s.lent, "the game filled the left hand itself meanwhile: it is the game's, nothing is put back over it");
  }
  {
    State s;
    Fields b = empty;
    b = Step(&s, true, kCd, true, RightGun(kRifle), b).fields;
    const Act act = Step(&s, true, kOtherCd, false, RightGun(kRifle), empty);
    Check(!act.write && !s.lent, "another body is drawn (a new level): the old one is never written to");
  }
  {
    State s;
    Fields b = empty;
    b = Step(&s, true, kCd, true, RightGun(kRifle), b).fields;
    const Act act = Step(&s, true, kCd, true, RightGun(kShotgun), b);
    Check(act.write && act.fields.model == kShotgun && s.lent && act.restored && act.lent_now, "another gun in the right hand, its magazine wanted at once: the left hand shows the new gun's");
    b = act.fields;
    const Act back = Step(&s, true, kCd, false, RightGun(kShotgun), b);
    Check(back.write && back.fields == empty, "and what is given back in the end is still the empty hand from before the first loan");
  }
  {
    State s;
    Fields b = empty;
    b = Step(&s, true, kCd, true, RightGun(kRifle), b).fields;
    Fields none = RightGun(0);
    const Act act = Step(&s, false, kCd, true, none, b);
    Check(act.write && act.fields.model == 0 && !s.lent, "the right hand empty (asked at record B only): given back, never a lone gun in the left hand");
  }
  {
    State s;
    Fields game = RightGun(kPistol);
    game.bone = 23;
    game.attach = 1;
    const Act act = Step(&s, true, kCd, true, RightGun(kPistol), game);
    Check(!act.write && !s.lent, "the game holds a second pistol in the left hand: that one is the magazine as before, nothing lent");
    const Act none = Step(&s, true, kCd, true, RightGun(0), empty);
    Check(!none.write && !s.lent, "no gun in the right hand: nothing to lend");
  }
  std::printf("the draw copy is made anew every frame (seen live on b109)\n");
  {
    State s;
    Fields b = Step(&s, true, kCd, true, RightGun(kRifle), empty).fields;
    Act act = Step(&s, true, kCd, true, RightGun(kRifle), empty);       // the next draw: record B reads empty again
    Check(act.write && act.lent_now && act.refreshed && !act.taken && s.lent && act.fields == b, "still wanted: lent again for this draw, and not counted as the game's own");
    act = Step(&s, true, kCd, false, RightGun(kRifle), empty);
    Check(!act.write && act.refreshed && !act.taken && !s.lent, "the magazine gone: nothing to put back, nothing written");
  }
  std::printf("where the magazine sits in the left hand\n");
  {
    const float zero[3] = {0, 0, 0};
    float out[3];
    const float pistol[3] = {0.33f, 0.0f, 0.77f};
    dkgm::LeftOff(pistol, true, zero, out);
    Check(out[0] == 0.0f && out[1] == 0.0f && out[2] == 0.0f, "a pistol: where the model has it (as worn since b063)");
    const float rifle[3] = {4.13f, 0.0f, 1.16f};   // the assault rifle's magazine pivot (vr_gun_table.cpp)
    dkgm::LeftOff(rifle, false, zero, out);
    Check(std::fabs(rifle[0] + out[0] - dkgm::kLeftRef[0]) < 1e-6f && std::fabs(rifle[2] + out[2] - dkgm::kLeftRef[2]) < 1e-6f, "the assault rifle: its magazine's top lands where a pistol's is, in the palm");
    Check(out[0] < -3.5f, "that is nearly four world units back from where the rifle carries it");
    const float tune[3] = {0.5f, -0.25f, 1.0f};
    float tuned[3];
    dkgm::LeftOff(rifle, false, tune, tuned);
    Check(std::fabs(tuned[0] - out[0] - 0.5f) < 1e-6f && std::fabs(tuned[1] + 0.25f) < 1e-6f && std::fabs(tuned[2] - out[2] - 1.0f) < 1e-6f, "the tune numbers are added on top");
    dkgm::LeftOff(pistol, true, tune, tuned);
    Check(tuned[0] == 0.5f && tuned[2] == 1.0f, "for a pistol too");
    dkgm::Out o{};
    o.left_draw = true;
    for (int i = 0; i < 3; ++i) o.left_off[i] = out[i];
    const dkgm::Bone mag = dkgm::BoneOf(o, true, 2, 3, 2), other = dkgm::BoneOf(o, true, 0, 3, 2);
    Check(!mag.hide && mag.off[0] == out[0] && mag.off[2] == out[2] && other.hide, "the left copy: its magazine moved by that, every other bone folded away");
    const dkgm::Bone right = dkgm::BoneOf(o, false, 2, 3, 2);
    Check(right.off[0] == 0.0f && !right.hide, "the gun in the right hand is not touched by it");
  }
  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
