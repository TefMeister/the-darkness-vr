// "Is the right hand holding still?" (DC-003, DRK-053, 2026-12-24). Pure logic, no SDK; tests/hand_still.
// The player has two tied hand objects and both are fed the SAME controller reading, so comparing one feed with the last
// feed always found "moved 0" on the second one: a gun's place in the hand was learned from a moving hand and saved for
// good. The hand is compared only when the reading is a new one (its serial, dkxr::HandSample); a repeat keeps the answer.
#pragma once
#include <cstdint>

namespace dkgun {

struct HandStill {
  float prev[3] = {};
  uint32_t serial = 0;   // the reading compared last; 0 = none yet (readings count from 1)
  bool still = false;

  bool Step(uint32_t now_serial, const float pt[3], float limit) {
    if (now_serial == serial) return still;
    float moved2 = 0.0f;
    for (int i = 0; i < 3; ++i) {
      const float d = pt[i] - prev[i];
      moved2 += d * d;
      prev[i] = pt[i];
    }
    still = serial != 0u && moved2 <= limit * limit;   // the very first reading has nothing to be compared with
    serial = now_serial;
    return still;
  }
};

}  // namespace dkgun
