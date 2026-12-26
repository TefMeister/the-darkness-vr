// Tests for vr_reserve_logic.h (2026-12-26, DRK-069). See README.txt.
#include <cstdio>

#include "../../src/vr_reload_logic.h"
#include "../../src/vr_reserve_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
unsigned g_seed = 12345u;
int Rand(int n) { g_seed = g_seed * 1664525u + 1013904223u; return static_cast<int>((g_seed >> 8) % static_cast<unsigned>(n)); }
}  // namespace

int main() {
  using namespace dkres;
  // the kinds, from the flags2 values seen in the logs
  Check(KindOf(0x49017u, 7) == kSwap && KindOf(0x50017u, 30) == kSwap, "pistols and the SMG (0x..17): the swap kind");
  Check(KindOf(0x50000u, 20) == kMagazine && KindOf(0x50040u, 20) == kMagazine, "the long guns (0x50000, 0x50040): the magazine kind");
  Check(KindOf(0x50000u, 0) == kNone && KindOf(0x50000u, -1) == kNone && KindOf(0x50000u, 800) == kNone,
        "no magazine, the 'never drawn from' size and the 800-round gun: not ours");
  {
    const Fill f = PushHome(0, 20, 1, 0);
    Check(f.rounds == 20 && f.mags == 0 && f.bank == 0 && f.used, "empty gun, one spare: full, the spare used");
  }
  {
    const Fill f = PushHome(10, 20, 1, 0);
    Check(f.rounds == 20 && f.mags == 0 && f.bank == 10 && f.used, "half a magazine taken out early: its 10 rounds go to the bank");
    const Fill g = PushHome(5, 20, 0, f.bank);
    Check(g.rounds == 15 && g.mags == 0 && g.bank == 0 && !g.used, "no spare left: the bank's rounds go in with what the gun had");
  }
  {
    const Fill f = PushHome(12, 20, 3, 9);
    Check(f.rounds == 20 && f.mags == 3 && f.bank == 1 && !f.used, "gun and bank together hold a magazine: no spare used");
  }
  {
    const Fill f = PushHome(0, 20, 0, 0);
    Check(f.rounds == 0 && !f.used, "nothing anywhere: still nothing (the caller keeps the gun empty)");
    const Fill g = PushHome(20, 20, 2, 0);
    Check(g.rounds == 20 && g.mags == 2 && g.bank == 0, "a full gun: nothing changes");
    const Fill h = PushHome(7, 800, 2, 0);
    Check(h.rounds == 7 && h.mags == 2, "a size that is not ours: nothing changes");
  }
  {
    bool same = true, in_size = true;
    for (int i = 0; i < 20000; ++i) {
      const int size = 1 + Rand(64), have = Rand(size + 1), mags = Rand(5), bank = Rand(size);
      const Fill f = PushHome(have, size, mags, bank);
      if (f.rounds + f.bank + f.mags * size != have + bank + mags * size) same = false;
      if (f.rounds > size || f.rounds < 0 || f.bank < 0 || f.mags < 0) in_size = false;
    }
    Check(same, "rounds + bank + magazines x size is unchanged over 20000 random reloads");
    Check(in_size, "and the gun never holds more than its size, nothing goes below 0");
  }
  Check(HipHasOne(kSwap, 1, 0, 0, false, 0) && !HipHasOne(kSwap, 0, 5, 5, false, 0), "the swap kind: the hip gives while a spare gun is carried");
  Check(HipHasOne(kMagazine, 0, 1, 0, false, 0) && HipHasOne(kMagazine, 0, 0, 3, false, 0) && !HipHasOne(kMagazine, 3, 0, 0, false, 0),
        "the magazine kind: while a spare magazine or loose rounds are there");
  Check(HipHasOne(kSwap, 0, 0, 0, true, 4) && !HipHasOne(kSwap, 0, 0, 0, true, 0) && !HipHasOne(kSwap, 0, 0, 0, false, 4),
        "a magazine dropped with no spare: the hip hands its rounds back, but only then");
  Check(!HipHasOne(kNone, 9, 9, 9, true, 9), "a gun that is not ours: never");
  {
    // the rules beside it: a rounds gun keeps what is in it while more is fetched, and a gun that cannot be racked owes none
    dkrl::Reload r;
    Check(r.TakeMagazine(true, false) && r.MagazineInGun() && r.Drops() == 0u && !r.HoldFire(), "shells taken from the hip: nothing drops out of the gun, it still fires");
    Check(r.Seat(true) && !r.RackDue(), "pushed in with rounds still in the gun: no rack");
    dkrl::Reload e;
    e.ShotWouldEmpty();
    e.TakeMagazine(true, false);
    Check(e.Seat(false) && !e.RackDue() && !e.HoldFire(), "a revolver shot dry and loaded: fires at once, no rack owed");
    dkrl::Reload p;
    p.ShotWouldEmpty();
    p.TakeMagazine(true, false);
    Check(p.Seat(true) && p.RackDue() && p.HoldFire(), "a pump gun shot dry and loaded: a rack is due");
    p.Rack();
    Check(!p.HoldFire(), "pumped: it fires");
  }
  std::printf("PASSES=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
