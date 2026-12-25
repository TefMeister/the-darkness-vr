// Tests for vr_carried_logic.cpp (2026-12-25). See README.txt.
#include <cstdio>
#include <cstring>

#include "../../src/vr_carried_logic.h"

using namespace dkcar;
static int fails = 0;
static void Check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
  if (!ok) ++fails;
}

int main() {
  //                 number mag rounds uid held
  Item bag[] = {{0, -1, 0, 1, false}, {1, 7, 3, 2, true}, {1, 8, 8, 3, false}, {1, 7, 7, 4, false}, {1, 12, 5, 5, false}, {21, 12, 12, 6, false}};
  const int n = 6;
  Kind k[kMaxKinds];
  Check(Kinds(bag, n, k, kMaxKinds) == 5, "1911 twice, .50, SO2, combat shotgun and the empty hands are five kinds");
  Check(k[1].mag == 7 && k[1].count == 2 && k[1].held, "two 1911s are one kind of two, in hand");
  Check(k[2].mag == 8 && !k[2].held, "the .50 beside a held 1911 does not count as held");
  Check(Kinds(bag, n, k, 2) == 2 && k[1].count == 2, "a full list still counts what it holds");
  Check(Kinds(bag, 0, k, kMaxKinds) == 0, "nothing carried, no kinds");

  Check(UidOf(bag, n, 1, 8) == 3, "the .50 asked for is the .50, not the first number 1");
  Check(UidOf(bag, n, 1, 7) == 2, "the 1911 in hand stays the one in hand, however few rounds");
  bag[1].held = false;
  Check(UidOf(bag, n, 1, 7) == 4, "the fuller 1911 is taken when none is in hand");
  bag[1].rounds = 7;
  Check(UidOf(bag, n, 1, 7) == 2, "of two full ones the first, as the game does");
  Check(UidOf(bag, n, 1, 6) == -1, "a revolver that is not carried is not found");

  LastKinds last;
  Check(last.Pick(bag, n, 1) == -1, "nothing remembered: the game's own first pistol");
  bag[2].held = true;
  last.Note(bag, n);
  bag[2].held = false;
  Check(last.Pick(bag, n, 1) == 3, "the .50 was in hand last: the hip gives the .50");
  Check(last.Pick(bag, n, 21) == -1, "one kind of that number: the game's own call");
  Item no50[] = {bag[0], bag[1], bag[4]};
  Check(last.Pick(no50, 3, 1) == -1, "the remembered gun is gone: the game's own first pistol");
  Check(last.Pick(bag, n, 0) == -1 && last.Pick(bag, n, -1) == -1 && last.Pick(bag, n, 513) == -1, "numbers out of range are left alone");
  Item clone[] = {{513, 7, 7, 9, true}};
  last.Note(clone, 1);
  Check(last.Pick(bag, n, 1) == 3, "a held number out of range is not remembered");

  char buf[32];
  Check(!std::strcmp(Name(1, 7, buf, sizeof(buf)), "1911") && !std::strcmp(Name(1, 8, buf, sizeof(buf)), ".50 pistol"), "the pistols have their own names");
  Check(!std::strcmp(Name(1, 9, buf, sizeof(buf)), "Pistol"), "a pistol of an unknown size is still a pistol");
  Check(!std::strcmp(Name(21, 12, buf, sizeof(buf)), "Combat shotgun") && !std::strcmp(Name(0, -1, buf, sizeof(buf)), "Empty hands"), "a long gun and the empty hands");
  Check(!std::strcmp(Name(10, 800, buf, sizeof(buf)), "Weapon 10"), "an unnamed number shows its number");
  std::printf("FAILS=%d\n", fails);
  return fails;
}
