// DC-003 (DRK-053): a hand that moves is never "still", however many feeds share one controller reading.
#include "../../src/vr_hand_still.h"

#include <cstdio>

static int fails = 0;
static void Check(bool ok, const char* what) { std::printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) ++fails; }

int main() {
  constexpr float kLimit = 0.5f;
  {   // swinging: 2 units a reading, every reading fed twice (two tied hand objects), some three times
    dkgun::HandStill h;
    int still = 0, feeds = 0;
    for (uint32_t s = 1; s <= 100; ++s)
      for (int f = 0; f < (s % 5 == 0 ? 3 : 2); ++f, ++feeds) {
        const float p[3] = {2.0f * s, 0, 0};
        still += h.Step(s, p, kLimit) ? 1 : 0;
      }
    std::printf("     swinging: still at %d of %d feeds\n", still, feeds);
    Check(still == 0, "a swinging hand is never still");
  }
  {   // held: 0.05 units of tremble a reading
    dkgun::HandStill h;
    int still = 0;
    for (uint32_t s = 1; s <= 100; ++s)
      for (int f = 0; f < 2; ++f) {
        const float p[3] = {s % 2 ? 0.05f : 0.0f, 0, 0};
        still += h.Step(s, p, kLimit) ? 1 : 0;
      }
    Check(still == 198, "a held hand is still from its second reading on, at every feed");
  }
  {   // it stops: still again one reading later
    dkgun::HandStill h;
    const float a[3] = {0, 0, 0}, b[3] = {5, 0, 0};
    h.Step(1, a, kLimit); h.Step(2, b, kLimit);
    Check(!h.Step(2, b, kLimit), "the same reading again does not make a moved hand still");
    Check(h.Step(3, b, kLimit), "the next reading at the same place does");
  }
  std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
  return fails ? 1 : 0;
}
