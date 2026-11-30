// Tests for vr_reload_logic.cpp (2026-11-30). See README.txt.
#include <cstdio>

#include "../../src/vr_reload_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
}  // namespace

int main() {
  using dkrl::Reload;
  {
    Reload r;
    Check(!r.HoldFire(), "a fresh gun fires");
    r.ShotWouldEmpty();
    Check(r.HoldFire() && r.Empty(), "the last round held back: empty, the trigger held");
    Check(!r.TakeMagazine(false), "no spare pistol carried: no magazine from the hip");
    Check(r.TakeMagazine(true) && r.MagazineInHand(), "a spare carried: a magazine in the left hand");
    Check(r.Seat(), "pushed home: the game is asked for its swap");
    Check(r.WasEmptyAtSeat(), "it was empty when the magazine went home (the held-back round not counted)");
    Check(r.TakeSwapRequest() && !r.TakeSwapRequest(), "the swap request is taken once");
    Check(!r.Empty() && r.RackDue() && r.HoldFire(), "after an empty reload: a rack is due, the trigger still held");
    r.Rack();
    Check(!r.HoldFire(), "racked: the gun fires again");
  }
  {
    Reload r;
    r.TakeMagazine(true);
    Check(r.Seat() && !r.RackDue() && !r.HoldFire() && !r.WasEmptyAtSeat(), "a magazine with rounds still in the gun: no rack due");
  }
  {
    Reload r;
    Check(!r.Seat(), "an empty hand pushed into the well: nothing");
    r.TakeMagazine(true);
    r.DropMagazine();
    Check(!r.MagazineInHand() && !r.Seat(), "a magazine dropped: nothing to seat");
  }
  {
    Reload r;
    r.Rack();
    Check(!r.HoldFire() && !r.RackDue(), "a rack with none due changes nothing");
    r.ShotWouldEmpty();
    r.WeaponChanged();
    Check(!r.HoldFire(), "another weapon taken out: its own state is clean");
  }
  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
