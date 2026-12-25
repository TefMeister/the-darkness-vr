// The Darkness VR: ten holster slots for the right grip (2026-12-25, DRK-063 / DRK-064). Pure logic, no SDK; tests/slots/.
//
// Tefa 2026-12-25: "have short and long press on all 5 holster spots - 2 hips 2 shoulders and 1 right back so basically
// have 10 holster spots in total for RG alone ... i need a way to be able to put guns in whatever holsters i want to, or
// have the ones i don't need in the inventory just sitting there until i have ammo for them. that includes darkness guns";
// and on how a gun is chosen for a holster: "aim with the controller and let go of B to pick it".
//
// So: a gun picked on the wheel waits a while for its place (Waiting); the next right grip at a spot puts it in that
// spot's short or long slot (Presser, Table) and it leaves the hand. A gun without a slot stays on the wheel.
// The press is Silent Hill 2's (settings.h HOLSTER_LONG_PRESS_S, SH2-107): let go = short, kept held 0.4 s = long; a spot
// that has only one gun to give gives it at the press; at the held gun's own spot it goes back at the press.
#pragma once

#include <cstdint>
#include <string>

#include "vr_carried_logic.h"
#include "vr_holster_logic.h"

namespace dkslot {

constexpr int kSlots = dkhol::kSpots * 2;
constexpr int Slot(int spot, bool is_long) { return spot * 2 + (is_long ? 1 : 0); }

const char* SpotKey(int spot);   // "rhip" ...: the bridge's, the app's and the file's name of a spot

// ---- the press ---------------------------------------------------------------------------------------------------
struct PressIn {
  int pressed = dkhol::kNoSpot;   // the spot the right grip was squeezed at, this sample only
  bool grip = false;
  bool two = false;               // short and long mean different things at that spot (read at the press only)
  int64_t now_ms = 0;
};
struct Press { int spot = dkhol::kNoSpot; bool is_long = false; };   // spot: this press is decided now

class Presser {
 public:
  Press Step(const PressIn& in, int64_t long_ms);
  void Reset() { spot_ = dkhol::kNoSpot; }   // the level or the tracking is gone: the press never fires

 private:
  int spot_ = dkhol::kNoSpot;
  int64_t since_ = 0;
};

// ---- which gun lives where ---------------------------------------------------------------------------------------
class Table {
 public:
  // Untouched, the right hip's short slot gives "a pistol" as before: the kind in hand last (DRK-054), but never one that
  // has a slot of its own.
  Table();
  bool Place(int slot, int32_t number, int32_t mag);   // false: no such slot, or no gun. The gun leaves its old slot
  bool Has(int slot) const;
  int SlotOf(int32_t number, int32_t mag) const;       // the slot this gun was put in, or -1
  // The index in `items` of the gun this slot gives (the one in hand, else the one with the most rounds), or -1.
  int Find(int slot, const dkcar::Item* items, int n, const dkcar::LastKinds& last) const;
  bool LivesAt(int spot, const dkcar::Item& held) const;   // the gun in hand goes back at this spot

  std::string Text() const;            // one line a slot: "rhip.short = 1 7   (1911)"
  bool Parse(const std::string& text);  // false (nothing changed) when no line of it is a slot's

 private:
  struct Gun { int32_t number = 0; int32_t mag = 0; };   // number 0 = empty; mag kAnyMag = whichever of that number
  Gun gun_[kSlots];
};

// ---- the gun picked on the wheel ---------------------------------------------------------------------------------
class Waiting {
 public:
  void Set(int32_t number, int32_t mag, int64_t now_ms) { number_ = number; mag_ = mag; since_ = now_ms; }
  void Drop() { number_ = 0; }
  bool On(int64_t now_ms, int64_t for_ms) const { return number_ > 0 && now_ms - since_ <= for_ms; }
  int32_t number() const { return number_; }
  int32_t mag() const { return mag_; }

 private:
  int32_t number_ = 0, mag_ = 0;
  int64_t since_ = 0;
};

}  // namespace dkslot
