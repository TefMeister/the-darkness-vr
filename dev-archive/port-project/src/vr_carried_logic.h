// The Darkness VR: which guns are carried, told apart (2026-12-25, DRK-054, deep check DC-004). Pure logic, no SDK;
// tests/carried/ covers it.
//
// The game gives every pistol the item number 1 (+ 320): the 1911, the .50, the SO2, the revolvers, the Mauser
// [measured, Sv.xcr]. The wheel and the hip asked by number, and the game answers with the FIRST item of that number, so
// a second pistol could never be taken out. A KIND here is the number and the magazine size (+ 398) together: 1911 7,
// .50 8, SO2 and Mauser 12 (one from the city, one from the Otherworld), revolvers 6. Two 1911s stay one kind: the second
// is the first one's spare.
#pragma once

#include <cstddef>
#include <cstdint>

namespace dkcar {

constexpr int kMaxKinds = 24;      // more than the game has guns
constexpr int32_t kPistolNumber = 1;   // the one number several guns share
constexpr int kNumbers = 64;       // item numbers remembered by LastKinds (the highest known is 21)

struct Item { int32_t number = 0; int16_t mag = 0; int16_t rounds = 0; int32_t uid = -1; bool held = false; };
struct Kind { int32_t number = 0; int16_t mag = 0; int count = 0; bool held = false; };

bool Same(const Item& a, const Item& b);              // the same kind of gun
// The distinct kinds in `items`, in the order they are carried; returns how many (at most `max`).
int Kinds(const Item* items, int n, Kind* out, int max);
// The uid to equip for this number and magazine size: the one in hand, else the one with the most rounds (the first of
// equals). -1 = not carried.
int32_t UidOf(const Item* items, int n, int32_t number, int16_t mag);
// The name a wheel slice shows. `buf` is used only for a number nobody has named.
const char* Name(int32_t number, int16_t mag, char* buf, size_t len);

// The hip asks for "the pistol": the kind that was in hand last. Remembered per item number.
class LastKinds {
 public:
  void Note(const Item* items, int n);                // every readout: the held one is remembered
  // The uid the hip gets for this number, or -1 when the number holds one kind only (the game's own call is then right).
  int32_t Pick(const Item* items, int n, int32_t number) const;
  // The magazine size of the kind of this number last in hand; false = none yet (the holster slots, DRK-064).
  bool Mag(int32_t number, int16_t* mag) const;

 private:
  int16_t mag_[kNumbers] = {};
  bool known_[kNumbers] = {};
};

}  // namespace dkcar
