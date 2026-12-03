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
    Check(r.HeldRoundAtSeat(), "it was empty when the magazine went home (the held-back round not counted)");
    Check(r.TakeSwapRequest() && !r.TakeSwapRequest(), "the swap request is taken once");
    Check(!r.Empty() && r.RackDue() && r.HoldFire(), "after an empty reload: a rack is due, the trigger still held");
    r.Rack();
    Check(!r.HoldFire(), "racked: the gun fires again");
  }
  {
    Reload r;
    r.TakeMagazine(true);
    Check(r.Seat() && !r.RackDue() && !r.HoldFire() && !r.HeldRoundAtSeat(), "a magazine with rounds still in the gun: no rack due");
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
  // 2026-12-03 (DRK-025): B ejects the magazine; the shared gun rules (a magazine keeps its rounds, one in the chamber)
  {
    dkrl::Reload r;   // 7 counted, magazine in: B with no hand on it
    Check(r.Eject(7, false) == dkrl::Reload::kFell && !r.MagazineInGun() && r.Drops() == 1u, "B, no hand on it: the magazine falls");
    Check(r.Chambered() && !r.HoldFire(), "one round still in the chamber: the gun fires, the slide forward");
    Check(r.Eject(6, true) == dkrl::Reload::kNoMagazine, "B again with no magazine in the gun: nothing");
    r.Shot();
    Check(r.HoldFire() && r.Empty() && !r.Chambered(), "the chamber round fired with the magazine out: the slide locks, the trigger held");
    Check(r.TakeMagazine(true) && r.Drops() == 1u, "a fresh magazine from the hip: nothing more drops out");
    Check(r.Seat() && r.RackDue() && !r.HeldRoundAtSeat() && r.TakeSwapRequest(), "pushed home: filled (its count is real rounds), a rack due");
    r.Rack();
    Check(!r.HoldFire(), "racked: it fires");
  }
  {
    dkrl::Reload r;   // into the palm and back
    Check(r.Eject(7, true) == dkrl::Reload::kToHand && r.MagazineInHand() && r.OwnMagazineInHand(), "B with the hand on it: the magazine in the palm");
    Check(r.OwnRounds() == 6 && r.Drops() == 0u, "it holds 6 (one stayed in the chamber), and nothing fell");
    r.TakeMagazine(true);
    Check(r.OwnMagazineInHand() && r.Drops() == 0u, "the hip with the hand already full: it keeps the gun's own, nothing drops");
    Check(r.Seat() && !r.TakeSwapRequest() && !r.RackDue() && !r.HoldFire(), "put back: no fill from a spare, no rack, it fires");
    Check(r.MagazineInGun() && !r.OwnMagazineInHand(), "the gun shows its magazine again");
  }
  {
    dkrl::Reload r;   // in the palm, the chamber fired, put back: rack due
    r.Eject(5, true);
    r.Shot();
    Check(r.HoldFire(), "the chamber round fired: held");
    Check(r.Seat() && r.RackDue() && !r.Empty() && !r.TakeSwapRequest(), "its own magazine back (4 rounds): a rack due, no fill");
  }
  {
    dkrl::Reload r;   // an empty gun (the last round held back): its magazine comes out empty
    r.ShotWouldEmpty();
    Check(r.Eject(1, true) == dkrl::Reload::kToHand && r.OwnRounds() == 0 && !r.Chambered(), "empty gun: the magazine holds 0, the chamber is empty");
    Check(r.Seat() && r.Empty() && !r.RackDue() && r.HoldFire(), "the empty one put back: still empty, still held");
    r.TakeMagazine(true);
    Check(r.Seat() && r.HeldRoundAtSeat() && r.RackDue() && r.TakeSwapRequest(), "a fresh one: the held-back round not counted, a rack due");
  }
  {
    dkrl::Reload r;   // a rack due when ejected: no round in the chamber
    r.ShotWouldEmpty(); r.TakeMagazine(true); r.Seat(); r.TakeSwapRequest();
    Check(r.Eject(7, true) == dkrl::Reload::kToHand && !r.Chambered() && r.OwnRounds() == 7, "a rack due: all 7 in the magazine, none chambered");
    r.Seat();
    Check(r.RackDue() && r.HoldFire(), "put back: the rack is still due");
  }
  {
    dkrl::Reload r;   // the hand drops the gun's own magazine
    r.Eject(7, true);
    r.DropMagazine();
    Check(!r.MagazineInHand() && !r.OwnMagazineInHand() && !r.MagazineInGun(), "let go: gone from the hand, the gun still empty of a magazine");
    r.WeaponChanged();
    Check(r.MagazineInGun() && r.Chambered() && !r.HoldFire(), "another weapon: clean state");
  }
  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
