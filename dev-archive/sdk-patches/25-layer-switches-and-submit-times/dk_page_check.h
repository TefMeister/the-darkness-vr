// DK (SDK patch 25): "are all these pages in the card's copy already?", read without the lock and without a list.
// Game-free: dk_page_check_test.cpp beside the patch.
#pragma once

#include <atomic>
#include <cstdint>

namespace rex::graphics {

// flags: one bit a page, 1 = the card's copy is in step with the game's memory. Another thread clears bits (under the
// global lock) BEFORE it writes the page and before it tells the drawing thread to draw from it, so a plain ordered
// read here sees every change that matters to the draw at hand, exactly as a read under the lock would.
inline bool DkAllPagesValid(const uint64_t* flags, uint32_t page_first, uint32_t page_last) {
  const uint32_t block_first = page_first >> 6, block_last = page_last >> 6;
  for (uint32_t i = block_first; i <= block_last; ++i) {
    uint64_t wanted = UINT64_MAX;
    if (i == block_first) {
      wanted &= UINT64_MAX << (page_first & 63);
    }
    if (i == block_last) {
      wanted &= UINT64_MAX >> (63 - (page_last & 63));
    }
    const uint64_t valid =
        std::atomic_ref<uint64_t>(const_cast<uint64_t&>(flags[i])).load(std::memory_order_acquire);
    if ((valid & wanted) != wanted) {
      return false;
    }
  }
  return true;
}

}  // namespace rex::graphics
