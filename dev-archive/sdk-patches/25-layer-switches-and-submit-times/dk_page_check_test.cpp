// clang++ -std=c++20 -O2 dk_page_check_test.cpp -o t && ./t
#include "dk_page_check.h"

#include <cstdio>
#include <random>
#include <vector>

int main() {
  std::mt19937 rng(25);
  int wrong = 0, yes = 0;
  const int kCases = 400000;
  for (int n = 0; n < kCases; ++n) {
    std::vector<uint64_t> flags(5, UINT64_MAX);
    const int holes = rng() % 3;
    for (int h = 0; h < holes; ++h) {
      const uint32_t p = rng() % 320;
      flags[p >> 6] &= ~(uint64_t(1) << (p & 63));
    }
    uint32_t a = rng() % 320, b = rng() % 320;
    if (rng() % 4 == 0) a &= ~63u;
    if (rng() % 4 == 0) b |= 63u;
    if (a > b) std::swap(a, b);
    bool all = true;
    for (uint32_t p = a; p <= b; ++p) all = all && ((flags[p >> 6] >> (p & 63)) & 1);
    if (rex::graphics::DkAllPagesValid(flags.data(), a, b) != all) ++wrong;
    yes += all;
  }
  std::printf("%d cases, %d all valid, %d wrong\n", kCases, yes, wrong);
  return wrong != 0;
}
