// The Darkness VR: the wheel's picture (2026-12-01, DRK-021). Drawn on the CPU into RGBA pixels (sRGB values, alpha
// premultiplied) for SDK patch 19's rex_xr_overlay; the names with Windows' own font drawing (GDI). Testable without
// the game: tests/wheel/draw_test.cpp writes a picture to look at.
#pragma once
#include <cstdint>
#include <vector>

namespace dkwheel {

constexpr int kMaxSlices = 12;

struct Look {
  const char* title = "";               // in the middle when nothing is lit ("RIGHT HAND", "POWERS")
  const char* names[kMaxSlices] = {};   // slice 0 at the top, clockwise
  int count = 0;
  int lit = -1;                         // the slice pointed at (-1 = none)
  int current = -1;                     // what is in hand now (a thin ring; -1 = not known)
  bool usable[kMaxSlices] = {};         // false = greyed (not carried / not unlocked); all true when left as {}
  bool any_usable_given = false;        // set when `usable` was filled in
};

// Draws the wheel into px (side x side pixels, 4 bytes each). Returns false when the font drawing failed (the slices
// are drawn all the same).
bool DrawWheel(const Look& look, int side, std::vector<uint8_t>* px);

}  // namespace dkwheel
