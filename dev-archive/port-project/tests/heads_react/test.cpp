// Tests for vr_heads_react_logic.cpp (2026-12-17, DRK-044 / DRK-045). See README.txt.
#include <cmath>
#include <cstdio>

#include "../../src/vr_heads_react_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
bool Near(float a, float b, float tol) { return std::fabs(a - b) <= tol; }
const float kDt = 1.0f / 90.0f;
struct Run { int hits = 0, touches = 0; float tint_max = 0, look_max = 0; dkreact::Out last{}; };
void Go(dkreact::State* st, const dkreact::Settings& s, bool touching, float closing, float seconds, Run* r) {
  for (float t = 0; t < seconds; t += kDt) {
    r->last = dkreact::Step({touching, closing, kDt}, s, st);
    r->hits += r->last.hit; r->touches += r->last.touch;
    r->tint_max = std::fmax(r->tint_max, r->last.tint); r->look_max = std::fmax(r->look_max, r->last.look);
  }
}
}  // namespace

int main() {
  dkreact::Settings s;
  std::printf("a soft touch: the colour only\n");
  {
    dkreact::State st; Run r;
    Go(&st, s, true, 5.0f, 0.5f, &r);
    Check(r.touches == 1 && r.hits == 0, "one touch, no hit");
    Check(Near(r.last.tint, s.touch_tint, 1e-3f), "the colour comes up to a touch's strength and stays while touched");
    Check(r.look_max == 0.0f, "the head does not turn");
    Run r2; Go(&st, s, false, 0.0f, 0.3f, &r2);
    Check(r2.last.tint > 0.0f && r2.last.tint < s.touch_tint, "the hand gone: it is fading 0.3 s later");
    Run r3; Go(&st, s, false, 0.0f, 1.0f, &r3);
    Check(r3.last.tint == 0.0f, "... and gone within the fade time");
  }
  std::printf("a hard hit: colour, look, one hiss\n");
  {
    dkreact::State st; Run r;
    Go(&st, s, true, s.hard_speed + 10.0f, 0.1f, &r);
    Check(r.hits == 1, "one hit (so one hiss) however many frames the hand stays in fast");
    Run r2; Go(&st, s, false, 0.0f, 0.5f, &r2);
    Check(Near(r2.last.tint, s.hit_tint, 1e-3f), "the colour is at a hit's strength while the head looks");
    Check(Near(r2.last.look, 1.0f, 1e-3f), "0.5 s on, the head is turned to Jackie all the way");
    Run r3; Go(&st, s, true, s.hard_speed + 10.0f, 0.5f, &r3);
    Check(r3.hits == 0, "a second hit inside the rest time is no new hit");
    Run r4; Go(&st, s, false, 0.0f, s.look_s + s.look_out + 1.5f, &r4);
    Check(r4.last.look == 0.0f && r4.last.tint == 0.0f, "afterwards the head turns back and the colour goes");
    Run r5; Go(&st, s, true, s.hard_speed + 10.0f, 0.1f, &r5);
    Check(r5.hits == 1, "after the rest a hit counts again");
    dkreact::State st2; Run r6;
    Go(&st2, s, true, 2.0f, 4.0f, &r6);                       // a hand resting in the head ...
    Go(&st2, s, true, s.hard_speed * 5.0f, 0.3f, &r6);        // ... and the head's own sway reads as a fast closing
    Check(r6.hits == 0 && r6.touches == 1, "a hand resting in a swaying head is never a hit: only how it CAME counts");
  }
  std::printf("the switch\n");
  {
    dkreact::Settings c = s; c.on = 1;
    dkreact::State st; Run r;
    Go(&st, c, true, 500.0f, 0.5f, &r);
    Check(r.hits == 0 && r.look_max == 0.0f && r.tint_max > 0.0f, "1 = the colour only, however hard");
    c.on = 0;
    dkreact::State st0; Run r0;
    Go(&st0, c, true, 500.0f, 0.5f, &r0);
    Check(r0.hits == 0 && r0.touches == 0 && r0.tint_max == 0.0f && r0.look_max == 0.0f, "0 = nothing");
  }
  std::printf("the turn to Jackie\n");
  {
    float r[3][3];
    const float from[3] = {2, 0, 0}, to[3] = {0, 5, 0};
    dkreact::Turn(from, to, 1.0f, 180.0f, r);
    const float out[3] = {r[0][0] * 1, r[1][0] * 1, r[2][0] * 1};
    Check(Near(out[0], 0, 1e-5f) && Near(out[1], 1, 1e-5f) && Near(out[2], 0, 1e-5f), "a full turn carries the snout's line onto the line to the eyes");
    dkreact::Turn(from, to, 0.5f, 180.0f, r);
    Check(Near(r[0][0], std::cos(0.785398f), 1e-4f) && Near(r[1][0], std::sin(0.785398f), 1e-4f), "half the amount is half the angle");
    dkreact::Turn(from, to, 1.0f, 30.0f, r);
    Check(Near(r[0][0], std::cos(0.523599f), 1e-4f), "never more than the limit");
    dkreact::Turn(from, from, 1.0f, 180.0f, r);
    Check(r[0][0] == 1.0f && r[1][1] == 1.0f && r[0][1] == 0.0f, "already looking: no turn");
    const float back[3] = {-1, 0, 0};
    dkreact::Turn(from, back, 1.0f, 180.0f, r);
    Check(Near(r[0][0], -1.0f, 1e-4f), "straight behind: it still turns round (about a line across)");
    const float zero[3] = {0, 0, 0};
    dkreact::Turn(from, zero, 1.0f, 180.0f, r);
    Check(r[0][0] == 1.0f && r[2][2] == 1.0f, "no direction known: no turn");
  }
  std::printf("\nPASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
