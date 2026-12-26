// The Darkness VR: where a gun's spare rounds are and what a fresh magazine pushed home does to them (2026-12-26, DRK-069;
// the plan: engine-research/2026-12-23-reader-long-gun-reserve-and-reload.md, section 5). Pure logic, no SDK;
// vr_hand_reload.cpp feeds it; tests/reserve/ covers it.
//
// TWO KINDS OF RESERVE in the game's data [inferred-static 2026-12-23; item + 872 verified-live 2026-12-23, n=2]:
//   swap      flags2 (item + 584) bit 0x2 `throwawayonempty`: the pistols, the revolvers, the Mauser, the SMG. Every gun
//             stays its own item; the reserve is the other guns of that kind carried.
//   magazine  the rifles and both shotguns: guns of one number merge; the reserve is whole magazines at item + 872.
//
// THE BANK (the magazine kind only): a magazine taken out before it is empty keeps its rounds (the shared gun rule of
// 2026-10-31, "the non-spent bullets will still be in my inventory"). The game has no place for loose rounds, so they are
// ours: `bank`, per gun number. Once the bank and the gun together hold a whole magazine, the next one costs no spare.
// Always true: rounds + bank + mags x size is the same before and after.
#pragma once

#include <cstdint>

namespace dkres {

enum Kind : int { kNone = 0, kSwap = 1, kMagazine = 2 };

constexpr uint32_t kThrowAwayOnEmpty = 0x2u;
constexpr int kBiggestMagazine = 200;         // above this it is one of the Otherworld's endless guns (800): the game's own

inline bool SizeOk(int size) { return size > 0 && size <= kBiggestMagazine; }

inline Kind KindOf(uint32_t flags2, int size) {
  if (!SizeOk(size)) return kNone;
  return (flags2 & kThrowAwayOnEmpty) != 0u ? kSwap : kMagazine;
}

struct Fill {
  int rounds;                 // in the gun afterwards
  int mags;                   // spare magazines afterwards
  int bank;                   // loose rounds afterwards
  bool used;                  // a spare magazine was used up
};

// have = rounds in the gun that really are there (the held-back round is not one of them).
inline Fill PushHome(int have, int size, int mags, int bank) {
  if (have < 0) have = 0;
  if (mags < 0) mags = 0;
  if (bank < 0) bank = 0;
  if (!SizeOk(size)) return Fill{have, mags, bank, false};
  const int loose = have + bank;
  if (loose >= size) return Fill{size, mags, loose - size, false};
  if (mags > 0) return Fill{size, mags - 1, loose, true};
  return Fill{loose, mags, 0, false};
}

// Does the left hip have something to give? A spare, loose rounds, or (a magazine dropped with nothing else left, fault 5
// of the plan) the rounds the count still holds beyond the chamber.
inline bool HipHasOne(Kind kind, int spare_guns, int mags, int bank, bool magazine_out, int beyond_chamber) {
  if (kind == kNone) return false;
  if (kind == kSwap ? spare_guns > 0 : (mags > 0 || bank > 0)) return true;
  return magazine_out && beyond_chamber > 0;
}

}  // namespace dkres
