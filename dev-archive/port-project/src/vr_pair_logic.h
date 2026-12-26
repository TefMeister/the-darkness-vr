// The Darkness VR: which gun the game may take as the hidden left partner (2026-12-26, DRK-066). Pure logic, no SDK;
// tests/pair/.
//
// The game pairs every pistol: when one comes into the right hand it moves ANOTHER item of the same item number into
// inventory 2 as the left gun, the first it finds, and copies the right gun only when it finds none
// (sub_8232D4E0 [inferred-static 2026-12-26]). All pistols share number 1, so with a .50 in the right hand the SO2 sat
// in inventory 2 [measured 2026-12-26, port b101, n=1]: hidden by gun.one, off the wheel, its holster silent.
// The rule here: the partner is a gun of the SAME KIND (number and magazine size), or the game's own copy.
#pragma once

#include <cstdint>

namespace dkpair {

constexpr int32_t kNone = -1;

struct Item { int32_t number = 0; int16_t mag = 0; int16_t rounds = 0; int32_t uid = kNone; };

// The numbers whose pairing is ours: the pistols (1) and the SMG (4). The Darkness guns (7) are two different guns on
// purpose and stay the game's.
inline bool Ours(int32_t number) { return number == 1 || number == 4; }

inline bool SameKind(const Item& a, const Item& b) { return a.number == b.number && a.mag == b.mag; }

// The uid of the partner for items[right]: another item of its kind with rounds in it; of several the one with the
// FEWEST rounds (the fuller ones stay spares for the hand reload). kNone = none: the game copies the right gun.
inline int32_t Partner(const Item* items, int n, int right) {
  if (right < 0 || right >= n) return kNone;
  int32_t uid = kNone;
  int16_t best = 0;
  for (int i = 0; i < n; ++i) {
    if (i == right || !SameKind(items[i], items[right]) || items[i].uid == items[right].uid) continue;
    if (items[i].rounds <= 0) continue;
    if (uid == kNone || items[i].rounds < best) { uid = items[i].uid; best = items[i].rounds; }
  }
  return uid;
}

// While the game looks for a partner and none of the right kind is carried: an item of the same number but another
// kind must not be found (the game then makes its copy).
inline bool Hide(const Item& it, const Item& right) { return it.number == right.number && it.mag != right.mag; }

}  // namespace dkpair
