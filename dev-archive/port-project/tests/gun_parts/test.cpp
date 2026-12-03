// Tests for vr_gun_parts.cpp (2026-11-30). See README.txt.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "../../src/vr_gun_dock.h"
#include "../../src/vr_gun_parts.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
void Turn(const float k[3], float a, const float v[3], float out[3]) {
  const float c = std::cos(a), s = std::sin(a);
  const float kxv[3] = {k[1] * v[2] - k[2] * v[1], k[2] * v[0] - k[0] * v[2], k[0] * v[1] - k[1] * v[0]};
  const float kv = k[0] * v[0] + k[1] * v[1] + k[2] * v[2];
  for (int i = 0; i < 3; ++i) out[i] = v[i] * c + kxv[i] * s + k[i] * kv * (1.0f - c);
}
void TurnAxes(const float k[3], float a, const float in[3][3], float out[3][3]) {
  for (int r = 0; r < 3; ++r) Turn(k, a, in[r], out[r]);
}
float Diff3(const float a[3], const float b[3]) {
  float m = 0;
  for (int i = 0; i < 3; ++i) m = std::fmax(m, std::fabs(a[i] - b[i]));
  return m;
}
const float kIdent[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
const float kAx1[3] = {0.26726f, 0.53452f, 0.80178f};
const float kAx2[3] = {0.0f, 0.6f, 0.8f};

// a point at (x, y, f) along the right controller's axes from its grip point
void Along(const dkparts::In& in, const float l[3], float out[3]) {
  for (int i = 0; i < 3; ++i)
    out[i] = in.right_pt[i] + l[0] * in.right_ax[0][i] + l[1] * in.right_ax[1][i] + l[2] * in.right_ax[2][i];
}
dkparts::In Base() {
  dkparts::In in{};
  TurnAxes(kAx1, 0.7f, kIdent, in.right_ax);
  TurnAxes(kAx2, -1.1f, kIdent, in.left_ax);
  in.right_pt[0] = 100; in.right_pt[1] = -50; in.right_pt[2] = 30;
  in.gun = true;
  return in;
}
// docked on `zone` with the hand at its spot, grip held, trigger as given
dkparts::In DockedAt(dkparts::Parts* p, const dkparts::Settings& s, int zone) {
  dkparts::In in = Base();
  Along(in, s.spot[zone], in.left_pt);
  in.grip = true;
  p->Step(in, s);
  return in;
}
}  // namespace

int main() {
  using namespace dkparts;
  Settings s;

  // 1. the front grip behaves exactly as the old dock: the same random walk through both
  {
    dkdock::Settings ds;
    for (int i = 0; i < 3; ++i) ds.spot[i] = s.spot[kGrip][i];
    ds.reach = s.reach[kGrip];
    Settings ps = s;
    ps.reach[kSlide] = ps.reach[kWell] = 0.0f;     // only the front grip can catch
    dkdock::Dock d;
    Parts p;
    std::srand(7);
    float worst = 0;
    int same = 0, docks = 0;
    for (int n = 0; n < 2000; ++n) {
      In in = Base();
      TurnAxes(kAx1, 0.01f * n, kIdent, in.right_ax);
      const float l[3] = {s.spot[kGrip][0] + (std::rand() % 200 - 100) * 0.1f,
                          s.spot[kGrip][1] + (std::rand() % 200 - 100) * 0.1f,
                          s.spot[kGrip][2] + (std::rand() % 200 - 100) * 0.1f};
      Along(in, l, in.left_pt);
      in.grip = (n / 7) % 3 != 0;
      in.trigger = (n / 5) % 2 == 0;
      in.gun = (n / 97) % 5 != 0;
      dkdock::In di{};
      di.grip = in.grip;
      di.gun = in.gun;
      for (int i = 0; i < 3; ++i) {
        di.right_pt[i] = in.right_pt[i];
        di.left_pt[i] = in.left_pt[i];
        for (int j = 0; j < 3; ++j) {
          di.right_ax[i][j] = in.right_ax[i][j];
          di.left_ax[i][j] = in.left_ax[i][j];
        }
      }
      const dkdock::Out a = d.Step(di, ds);
      const Out b = p.Step(in, ps);
      if (a.docked == (b.zone == kGrip)) ++same;
      if (a.docked) ++docks;
      worst = std::fmax(worst, Diff3(a.left_pt, b.left_pt));
      for (int r = 0; r < 3; ++r) worst = std::fmax(worst, Diff3(a.left_ax[r], b.left_ax[r]));
    }
    std::printf("  front grip vs the old dock: %d of 2000 steps agree, %d docked, worst difference %.6f\n", same, docks, worst);
    Check(same == 2000 && docks > 100 && worst < 1e-4f, "the front grip is the old dock, step for step (left trigger ignored there)");
  }

  // 2. the nearest zone in reach wins
  {
    Parts p;
    In in = Base();
    const float l[3] = {s.spot[kSlide][0], s.spot[kSlide][1] - 0.5f, s.spot[kSlide][2]};
    Along(in, l, in.left_pt);
    in.grip = true;
    Out o = p.Step(in, s);
    Check(o.zone == kSlide && !o.closed, "left grip at the slide: docked on the slide, hand open");
    float at[3];
    Along(in, s.spot[kSlide], at);
    Check(Diff3(o.left_pt, at) < 1e-4f, "the hand sits on the slide's spot");
  }
  {
    Parts p;
    In in = Base();
    const float l[3] = {s.spot[kWell][0] + 0.3f, s.spot[kWell][1], s.spot[kWell][2]};
    Along(in, l, in.left_pt);
    in.grip = true;
    Check(p.Step(in, s).zone == kWell, "left grip at the bottom of the handle: docked on the well");
  }

  // 3. the rack: close, pull back along the barrel (+back) past 80 %, let go = one rack; the hand rides back with it
  {
    Parts p;
    In in = DockedAt(&p, s, kSlide);
    in.trigger = true;
    Out o = p.Step(in, s);
    Check(o.closed && o.slide_back == 0.0f && !o.racked, "left trigger: the hand closes on the slide");
    bool racked_early = false;
    for (int n = 1; n <= 10; ++n) {
      const float l[3] = {s.spot[kSlide][0], s.spot[kSlide][1] + 0.2f * n, s.spot[kSlide][2]};
      Along(in, l, in.left_pt);
      o = p.Step(in, s);
      racked_early = racked_early || o.racked;
    }
    Check(std::fabs(o.slide_back - s.travel) < 1e-4f, "pulled 2 units back: the slide stops at its travel (1.6)");
    float want[3];
    const float back_spot[3] = {s.spot[kSlide][0], s.spot[kSlide][1] + s.travel, s.spot[kSlide][2]};
    Along(in, back_spot, want);
    Check(Diff3(o.left_pt, want) < 1e-4f, "the hand rides back with the slide, no further");
    Check(!racked_early, "no rack while still pulled back");
    in.trigger = false;
    o = p.Step(in, s);
    Check(o.racked && !o.closed && o.zone == kSlide, "trigger let go while back: one rack, the hand open, still docked");
    o = p.Step(in, s);
    Check(!o.racked && o.slide_back == 0.0f, "the next sample: no second rack, the slide home");
  }
  {
    Parts p;
    In in = DockedAt(&p, s, kSlide);
    in.trigger = true;
    p.Step(in, s);
    const float half[3] = {s.spot[kSlide][0], s.spot[kSlide][1] + 0.5f * s.travel, s.spot[kSlide][2]};
    Along(in, half, in.left_pt);
    p.Step(in, s);
    in.trigger = false;
    Check(!p.Step(in, s).racked, "pulled only half way and let go: no rack");
  }
  {
    Parts p;
    In in = DockedAt(&p, s, kSlide);
    in.trigger = true;
    p.Step(in, s);
    const float full[3] = {s.spot[kSlide][0], s.spot[kSlide][1] + s.travel, s.spot[kSlide][2]};
    Along(in, full, in.left_pt);
    p.Step(in, s);
    Along(in, s.spot[kSlide], in.left_pt);
    Out o = p.Step(in, s);
    Check(o.racked && o.closed, "pulled back and pushed home with the hand still closed: one rack");
  }

  // 4. the magazine (2026-12-02: no left trigger): docked on the well WITH a magazine = half way in; pushed up the
  //    handle (+up) by `push` = seated, once; the hand rides up with it
  {
    Parts p;
    In in = Base();
    Along(in, s.spot[kWell], in.left_pt);
    in.grip = true;
    in.magazine = true;
    Out o = p.Step(in, s);
    Check(o.zone == kWell && o.closed && !o.seated && o.well_in == 0.0f, "a magazine brought to the well with the left grip: half way in, no trigger");
    float want[3];
    const float low[3] = {s.spot[kWell][0], s.spot[kWell][1], s.spot[kWell][2] - s.mag_out};
    Along(in, low, want);
    Check(Diff3(o.left_pt, want) < 1e-4f, "the hand holds it mag_out below the well's spot");
    const float half[3] = {s.spot[kWell][0], s.spot[kWell][1], s.spot[kWell][2] + 0.5f * s.push};
    Along(in, half, in.left_pt);
    o = p.Step(in, s);
    const float mid[3] = {s.spot[kWell][0], s.spot[kWell][1], s.spot[kWell][2] - 0.5f * s.mag_out};
    Along(in, mid, want);
    Check(!o.seated && std::fabs(o.well_in - 0.5f) < 1e-4f && Diff3(o.left_pt, want) < 1e-4f, "pushed half the push: half the way in, the hand rides up with it");
    const float up[3] = {s.spot[kWell][0], s.spot[kWell][1], s.spot[kWell][2] + s.push + 0.1f};
    Along(in, up, in.left_pt);
    o = p.Step(in, s);
    Check(o.seated && o.well_in == 1.0f, "pushed in 1.1 units: the magazine is seated");
    in.magazine = false;                       // the reload took it
    o = p.Step(in, s);
    Along(in, s.spot[kWell], want);
    Check(!o.seated && o.well_in < 0.0f && !o.closed && Diff3(o.left_pt, want) < 1e-4f, "after it: not seated twice, the hand on the well's spot");
  }
  {
    Parts p;
    In in = DockedAt(&p, s, kWell);
    in.trigger = true;
    Out o = p.Step(in, s);
    const float up[3] = {s.spot[kWell][0], s.spot[kWell][1], s.spot[kWell][2] + s.push + 0.1f};
    Along(in, up, in.left_pt);
    Check(!o.closed && !p.Step(in, s).seated, "no magazine in the hand: the trigger and a push in the well do nothing");
  }
  {
    Parts p;
    In in = DockedAt(&p, s, kWell);
    in.magazine = true;
    p.Step(in, s);
    const float down[3] = {s.spot[kWell][0], s.spot[kWell][1], s.spot[kWell][2] - 2.0f};
    Along(in, down, in.left_pt);
    Check(!p.Step(in, s).seated, "pulled down out of the well: nothing");
  }
  // 4b. 2026-12-03 (DRK-025): a magazine in the well is taken away by pulling it down past pull_out; the hand then
  //     leaves the well with it and the well cannot catch again until the hand has been out of its reach
  {
    Parts p;
    In in = DockedAt(&p, s, kWell);
    in.magazine = true;                        // B dropped the gun's own magazine into the docked palm
    in.off = (1u << kGrip) | (1u << kSlide);   // as vr_one_gun.cpp: with a magazine in hand only the well catches
    Out o = p.Step(in, s);
    Check(o.zone == kWell && o.closed && o.well_in == 0.0f, "the magazine in the docked palm: half way out, held at the well");
    const float bit[3] = {s.spot[kWell][0], s.spot[kWell][1], s.spot[kWell][2] - 0.5f * s.pull_out};
    Along(in, bit, in.left_pt);
    o = p.Step(in, s);
    Check(o.zone == kWell && !o.pulled_out, "pulled half of pull_out: still at the well");
    const float out[3] = {s.spot[kWell][0], s.spot[kWell][1], s.spot[kWell][2] - s.pull_out - 0.1f};
    Along(in, out, in.left_pt);
    o = p.Step(in, s);
    Check(o.pulled_out && o.zone == kNone && !o.seated && o.well_in < 0.0f, "pulled past pull_out: the hand leaves the well with it");
    Check(Diff3(o.left_pt, in.left_pt) < 1e-4f, "and follows the controller again");
    Along(in, s.spot[kWell], in.left_pt);       // straight back up into the well, LG still held
    o = p.Step(in, s);
    Check(o.zone == kNone && !o.pulled_out, "back at the well without first leaving its reach: it does not catch");
    const float far[3] = {s.spot[kWell][0], s.spot[kWell][1], s.spot[kWell][2] - s.reach[kWell] - 1.0f};
    Along(in, far, in.left_pt);
    p.Step(in, s);
    Along(in, s.spot[kWell], in.left_pt);
    o = p.Step(in, s);
    Check(o.zone == kWell && o.closed && o.well_in == 0.0f, "out of reach and back: it catches again, half way in");
    const float up[3] = {s.spot[kWell][0], s.spot[kWell][1], s.spot[kWell][2] + s.push + 0.1f};
    Along(in, up, in.left_pt);
    Check(p.Step(in, s).seated, "pushed up: it goes back in");
  }
  {
    Parts p;
    In in = DockedAt(&p, s, kWell);
    in.magazine = true;
    in.off = (1u << kGrip) | (1u << kSlide);
    p.Step(in, s);
    const float out[3] = {s.spot[kWell][0], s.spot[kWell][1], s.spot[kWell][2] - s.pull_out - 0.1f};
    Along(in, out, in.left_pt);
    p.Step(in, s);
    in.grip = false;                           // LG let go away from the gun, then squeezed at the well again
    p.Step(in, s);
    in.grip = true;
    Along(in, s.spot[kWell], in.left_pt);
    Check(p.Step(in, s).zone == kWell, "LG let go after a pull-out: the well catches again at once");
  }

  // 5. the front grip never closes or racks
  {
    Parts p;
    In in = Base();
    Along(in, s.spot[kGrip], in.left_pt);
    in.grip = true;
    in.trigger = true;
    Out o = p.Step(in, s);
    Check(o.zone == kGrip && !o.closed, "left trigger on the front grip: nothing closes");
  }
  // 6. the slide locked back (2026-12-02): it sits kLockShare of its travel back, the hand docks on it there, and the
  //    rack is the rest of the travel
  {
    Parts p;
    In in = Base();
    in.slide_locked = true;
    in.left_pt[0] = in.right_pt[0] + 500.0f;   // the left hand far away
    Out o = p.Step(in, s);
    const float lock = kLockShare * s.travel;
    Check(o.zone == kNone && std::fabs(o.slide_back - lock) < 1e-5f, "locked, nobody touching it: the slide shows 75 % back");
    const float at[3] = {s.spot[kSlide][0], s.spot[kSlide][1] + lock, s.spot[kSlide][2]};
    Along(in, at, in.left_pt);
    in.grip = true;
    o = p.Step(in, s);
    float want[3];
    Along(in, at, want);
    Check(o.zone == kSlide && Diff3(o.left_pt, want) < 1e-4f, "the hand docks on the slide where it sits");
    in.trigger = true;
    p.Step(in, s);
    const float full[3] = {at[0], at[1] + 1.0f, at[2]};
    Along(in, full, in.left_pt);
    o = p.Step(in, s);
    Check(std::fabs(o.slide_back - s.travel) < 1e-4f && !o.racked, "pulled on: the slide stops at its full travel");
    in.trigger = false;
    o = p.Step(in, s);
    Check(o.racked, "let go: one rack");
    in.slide_locked = false;                   // the reload cleared the lock
    o = p.Step(in, s);
    Along(in, at, want);
    Check(o.slide_back == 0.0f && o.zone == kSlide && Diff3(o.left_pt, want) < 1e-4f, "the slide home, the docked hand does not jump");
  }
  {
    Parts p;
    In in = Base();
    in.slide_locked = true;
    const float lock = kLockShare * s.travel;
    const float at[3] = {s.spot[kSlide][0], s.spot[kSlide][1] + lock, s.spot[kSlide][2]};
    Along(in, at, in.left_pt);
    in.grip = true;
    p.Step(in, s);
    in.trigger = true;
    p.Step(in, s);
    const float little[3] = {at[0], at[1] + 0.3f * (s.travel - lock), at[2]};
    Along(in, little, in.left_pt);
    p.Step(in, s);
    in.trigger = false;
    Out o = p.Step(in, s);
    Check(!o.racked && std::fabs(o.slide_back - lock) < 1e-5f, "locked, pulled too little and let go: no rack, still locked back");
  }
  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
