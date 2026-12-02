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
  {   // 2026-12-02: the magazine seen in the gun
    Reload r;
    Check(r.MagazineInGun() && r.Drops() == 0u, "a fresh gun shows its magazine");
    r.TakeMagazine(false);
    Check(r.MagazineInGun() && r.Drops() == 0u, "no spare, no new magazine: the old one stays in");
    r.TakeMagazine(true);
    Check(!r.MagazineInGun() && r.Drops() == 1u, "a new magazine taken from the hip: the old one drops out");
    r.TakeMagazine(true);
    Check(r.Drops() == 1u, "a second grip with one already in hand: no second drop");
    r.DropMagazine();
    Check(!r.MagazineInGun() && !r.MagazineInHand(), "the new one let go: the well stays empty");
    r.TakeMagazine(true);
    Check(r.Drops() == 1u && r.Seat() && r.MagazineInGun(), "another taken (nothing left to drop) and pushed home: the gun shows a magazine");
    r.TakeMagazine(true);
    r.WeaponChanged();
    Check(r.MagazineInGun(), "another weapon taken out: it shows its own magazine");
  }
  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
