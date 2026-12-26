// Tests for vr_pair_logic.h (2026-12-26, DRK-066). See README.txt.
#include <cstdio>

#include "../../src/vr_pair_logic.h"

using namespace dkpair;
static int fails = 0;
static void Check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
  if (!ok) ++fails;
}

int main() {
  //              number mag rounds uid
  Item bag[] = {{1, 7, 7, 1}, {0, 0, 0, 2}, {7, 38, 0, 3}, {1, 8, 8, 8}, {13, 20, 16, 6}, {1, 12, 12, 17}, {1, 8, 3, 12}, {1, 8, 8, 20}, {1, 7, 0, 5}};
  const int n = 9;
  // the fault of 2026-12-26: the .50 (uid 8) in the right hand, the game took the SO2 (uid 17)
  Check(Partner(bag, n, 3) == 12, "the .50's partner is another .50, the one with the fewest rounds");
  Check(Partner(bag, n, 5) == kNone, "a lone SO2 has no partner to take: the game copies it");
  Check(Partner(bag, n, 0) == kNone, "a second 1911 with no rounds is not taken: the copy");
  Check(Partner(bag, n, 4) == kNone, "a lone rifle: none");
  Check(Partner(bag, n, -1) == kNone && Partner(bag, n, n) == kNone, "no right gun, no partner");
  Check(Partner(bag, 0, 0) == kNone, "nothing carried, no partner");
  Item twins[] = {{1, 7, 7, 1}, {1, 7, 7, 1}};
  Check(Partner(twins, 2, 0) == kNone, "the right gun's own uid is never its partner");
  Item full[] = {{1, 7, 2, 1}, {1, 7, 7, 4}, {1, 7, 5, 9}};
  Check(Partner(full, 3, 0) == 9, "of two spares the emptier one goes to the left, the fuller stays for the reload");

  Check(Hide(bag[5], bag[3]) && Hide(bag[0], bag[3]), "with the .50 held, the SO2 and the 1911 are out of the game's sight");
  Check(!Hide(bag[6], bag[3]), "another .50 is not hidden");
  Check(!Hide(bag[4], bag[3]) && !Hide(bag[1], bag[3]), "other numbers are never touched");

  Check(Ours(1) && Ours(4), "the pistols and the SMG are ours");
  Check(!Ours(7) && !Ours(13) && !Ours(0), "the Darkness guns, the rifle and the empty hands stay the game's");
  std::printf("FAILS=%d\n", fails);
  return fails ? 1 : 0;
}
