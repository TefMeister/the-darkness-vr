// vr_carried_logic.cpp -- see vr_carried_logic.h.
#include "vr_carried_logic.h"

#include <cstdio>

namespace dkcar {

namespace {
struct Named { int32_t number; int16_t mag; const char* name; };   // mag 0 = whatever its size
// numbers and sizes [measured, Sv.xcr RPGTEMPLATES_EVAL, engine-research/2026-12-23-reader-long-gun-reserve-and-reload.md]
constexpr Named kNames[] = {
    {0, 0, "Empty hands"},  {1, 7, "1911"},           {1, 8, ".50 pistol"},      {1, 6, "Revolver"},
    {1, 12, "SO2"},         {1, 0, "Pistol"},         {4, 0, "SMG"},             {7, 0, "Darkness guns"},
    {9, 0, "WW1 rifle"},    {13, 20, "Assault rifle"}, {14, 0, "Tactical rifle"}, {20, 0, "Riot shotgun"},
    {21, 0, "Combat shotgun"},
};
}  // namespace

bool Same(const Item& a, const Item& b) { return a.number == b.number && a.mag == b.mag; }

int Kinds(const Item* items, int n, Kind* out, int max) {
  int got = 0;
  for (int i = 0; i < n; ++i) {
    int k = 0;
    while (k < got && !(out[k].number == items[i].number && out[k].mag == items[i].mag)) ++k;
    if (k == got) {
      if (got >= max) continue;
      out[got++] = Kind{items[i].number, items[i].mag, 0, false};
    }
    ++out[k].count;
    out[k].held = out[k].held || items[i].held;
  }
  return got;
}

int32_t UidOf(const Item* items, int n, int32_t number, int16_t mag) {
  int best = -1;
  for (int i = 0; i < n; ++i) {
    if (items[i].number != number || items[i].mag != mag) continue;
    if (items[i].held) return items[i].uid;
    if (best < 0 || items[i].rounds > items[best].rounds) best = i;
  }
  return best < 0 ? -1 : items[best].uid;
}

const char* Name(int32_t number, int16_t mag, char* buf, size_t len) {
  for (const Named& k : kNames)
    if (k.number == number && (k.mag == 0 || k.mag == mag)) return k.name;
  std::snprintf(buf, len, "Weapon %d", static_cast<int>(number));
  return buf;
}

void LastKinds::Note(const Item* items, int n) {
  for (int i = 0; i < n; ++i)
    if (items[i].held && items[i].number > 0 && items[i].number < kNumbers) {
      mag_[items[i].number] = items[i].mag;
      known_[items[i].number] = true;
    }
}

int32_t LastKinds::Pick(const Item* items, int n, int32_t number) const {
  if (number <= 0 || number >= kNumbers || !known_[number]) return -1;
  bool more = false;
  const Item* first = nullptr;
  for (int i = 0; i < n; ++i) {
    if (items[i].number != number) continue;
    if (!first) first = &items[i];
    more = more || !Same(*first, items[i]);
  }
  return more ? UidOf(items, n, number, mag_[number]) : -1;
}

bool LastKinds::Mag(int32_t number, int16_t* mag) const {
  if (number <= 0 || number >= kNumbers || !known_[number]) return false;
  *mag = mag_[number];
  return true;
}

}  // namespace dkcar
