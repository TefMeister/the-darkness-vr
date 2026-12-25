// See vr_slots_logic.h.
#include "vr_slots_logic.h"

#include <cstdio>
#include <cstring>

namespace dkslot {
namespace {
constexpr int32_t kPistol = dkcar::kPistolNumber;
constexpr int32_t kAnyMag = -1000;      // "any" in the file
constexpr const char* kSpotKey[dkhol::kSpots] = {"rhip", "rshoulder", "lshoulder", "lhip", "rback"};   // the bridge's and the app's keys

// The same gun: by number; only the pistols need the magazine size too. (By number alone for the rest, so a slot still
// knows its gun should the game change that gun's magazine.)
bool SameGun(int32_t number_a, int32_t mag_a, int32_t number_b, int32_t mag_b) {
  return number_a == number_b && (number_a != kPistol || mag_a == mag_b);
}
}  // namespace

const char* SpotKey(int spot) { return spot >= 0 && spot < dkhol::kSpots ? kSpotKey[spot] : "none"; }

Press Presser::Step(const PressIn& in, int64_t long_ms) {
  Press p;
  if (in.pressed != dkhol::kNoSpot) {
    spot_ = dkhol::kNoSpot;
    if (!in.two) { p.spot = in.pressed; return p; }
    spot_ = in.pressed;
    since_ = in.now_ms;
    return p;
  }
  if (spot_ == dkhol::kNoSpot) return p;
  const bool held_long = in.now_ms - since_ >= long_ms;
  if (in.grip && !held_long) return p;
  p.spot = spot_;
  p.is_long = in.grip;   // still held when the time is up = long; let go = short
  spot_ = dkhol::kNoSpot;
  return p;
}

Table::Table() { gun_[Slot(dkhol::kRightHip, false)] = Gun{kPistol, kAnyMag}; }

bool Table::Place(int slot, int32_t number, int32_t mag) {
  if (slot < 0 || slot >= kSlots || number <= 0 || number >= dkcar::kNumbers) return false;
  const int old = SlotOf(number, mag);
  if (old >= 0) gun_[old] = Gun{};
  gun_[slot] = Gun{number, mag};
  return true;
}

bool Table::Has(int slot) const { return slot >= 0 && slot < kSlots && gun_[slot].number != 0; }

int Table::SlotOf(int32_t number, int32_t mag) const {
  for (int k = 0; k < kSlots; ++k)
    if (gun_[k].number != 0 && gun_[k].mag != kAnyMag && SameGun(gun_[k].number, gun_[k].mag, number, mag)) return k;
  return -1;
}

int Table::Find(int slot, const dkcar::Item* items, int n, const dkcar::LastKinds& last) const {
  if (!Has(slot)) return -1;
  const Gun& g = gun_[slot];
  int32_t mag = g.mag;
  if (mag == kAnyMag) {   // which pistol: the kind in hand last, else the first carried, of those without a slot of their own
    int first = -1;
    int16_t was = 0;
    const bool known = last.Mag(g.number, &was);
    bool have_last = false;
    for (int i = 0; i < n; ++i) {
      if (items[i].number != g.number || SlotOf(items[i].number, items[i].mag) >= 0) continue;
      if (first < 0) first = i;
      have_last = have_last || (known && items[i].mag == was);
    }
    if (first < 0) return -1;
    mag = have_last ? was : items[first].mag;
  }
  int best = -1;
  for (int i = 0; i < n; ++i) {
    if (!SameGun(items[i].number, items[i].mag, g.number, mag)) continue;
    if (items[i].held) return i;
    if (best < 0 || items[i].rounds > items[best].rounds) best = i;
  }
  return best;
}

bool Table::LivesAt(int spot, const dkcar::Item& held) const {
  if (held.number <= 0 || spot < 0 || spot >= dkhol::kSpots) return false;
  const int own = SlotOf(held.number, held.mag);
  if (own >= 0) return own / 2 == spot;
  for (int k = Slot(spot, false); k <= Slot(spot, true); ++k)
    if (gun_[k].number == held.number && gun_[k].mag == kAnyMag) return true;
  return false;
}

std::string Table::Text() const {
  std::string out = "# The Darkness VR: which gun lives in which holster (the right grip: short press, long press).\n"
                    "# number and magazine size; 0 = empty. Written by the game when a gun is put in a holster.\n";
  for (int k = 0; k < kSlots; ++k) {
    char line[120], name[32], mag[16];
    const Gun& g = gun_[k];
    std::snprintf(line, sizeof(line), "%s.%s = ", kSpotKey[k / 2], k % 2 ? "long" : "short");
    out += line;
    if (g.number == 0) { out += "0\n"; continue; }
    std::snprintf(mag, sizeof(mag), "%d", static_cast<int>(g.mag));
    const bool any = g.mag == kAnyMag;
    std::snprintf(line, sizeof(line), "%d %s   (%s)\n", static_cast<int>(g.number), any ? "any" : mag,
                  any ? "any pistol" : dkcar::Name(g.number, static_cast<int16_t>(g.mag), name, sizeof(name)));
    out += line;
  }
  return out;
}

bool Table::Parse(const std::string& text) {
  Table t;
  for (Gun& g : t.gun_) g = Gun{};
  int good = 0;
  for (size_t at = 0; at < text.size();) {
    size_t end = text.find('\n', at);
    if (end == std::string::npos) end = text.size();
    const std::string line = text.substr(at, end - at);
    at = end + 1;
    char spot[24] = "", press[8] = "", mag[16] = "";
    int number = -1;
    const int got = std::sscanf(line.c_str(), " %23[a-z].%7[a-z] = %d %15s", spot, press, &number, mag);
    if (got < 3) continue;
    const bool is_long = std::strcmp(press, "long") == 0;
    if (!is_long && std::strcmp(press, "short") != 0) continue;
    for (int s = 0; s < dkhol::kSpots; ++s) {
      if (std::strcmp(spot, kSpotKey[s]) != 0) continue;
      if (number == 0) { ++good; break; }   // an empty slot
      int m = 0;
      if (got == 4 && std::strcmp(mag, "any") == 0 && number == kPistol) { t.gun_[Slot(s, is_long)] = Gun{kPistol, kAnyMag}; ++good; }
      else if (got == 4 && std::sscanf(mag, "%d", &m) == 1 && t.Place(Slot(s, is_long), number, m)) ++good;
      break;
    }
  }
  if (good == 0) return false;
  *this = t;
  return true;
}

}  // namespace dkslot
