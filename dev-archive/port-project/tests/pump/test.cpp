// Tests for vr_pump_logic.h (2026-12-26, DRK-069). See README.txt.
#include <cstdio>

#include "../../src/vr_pump_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
}  // namespace

int main() {
  using dkpump::Pump;
  {
    Pump p;
    Check(!p.Step(false, -10.0f, 3.0f) && !p.closed(), "the hand open: nothing");
    Check(!p.Step(true, -10.0f, 3.0f) && p.closed() && p.pulled() == 0.0f, "the hand closes on the pump: the stroke starts there");
    Check(!p.Step(true, -8.5f, 3.0f) && p.pulled() == 1.5f, "pulled half way: no rack yet");
    Check(!p.Step(true, -7.0f, 3.0f) && p.pulled() == 3.0f, "pulled all the way back: still no rack, it has to come forward");
    Check(!p.Step(true, -4.0f, 3.0f) && p.pulled() == 3.0f, "pulled further than the pump goes: it stops at its travel");
    Check(p.Step(true, -9.8f, 3.0f), "pushed forward again: one rack");
    Check(!p.Step(true, -10.0f, 3.0f), "and only one");
  }
  {
    Pump p;
    p.Step(true, -10.0f, 3.0f);
    p.Step(true, -7.2f, 3.0f);
    Check(p.Step(false, -7.2f, 3.0f), "let go while pulled back: it springs home, one rack");
    Check(!p.Step(false, -7.2f, 3.0f), "and only one");
  }
  {
    Pump p;
    p.Step(true, -10.0f, 3.0f);
    p.Step(true, -8.5f, 3.0f);
    Check(!p.Step(false, -8.5f, 3.0f), "a half stroke let go: no rack");
    p.Step(true, -10.0f, 3.0f);
    p.Step(true, -12.0f, 3.0f);
    Check(p.pulled() == 0.0f, "pushed forward past where it closed: the stroke starts from there");
    p.Step(true, -9.5f, 3.0f);
    Check(!p.Step(true, -11.9f, 3.0f) == false, "then a full pull from there and home again is a rack");
  }
  {
    Pump p;
    Check(!p.Step(true, 0.0f, 0.0f) && !p.closed(), "no travel set: nothing");
  }
  std::printf("PASSES=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
