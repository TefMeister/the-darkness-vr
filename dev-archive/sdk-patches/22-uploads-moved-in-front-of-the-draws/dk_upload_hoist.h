// DK (The Darkness VR, SDK patch 22): which guest-memory uploads may be moved in front of a
// submission's draws.
//
// The stock path copies every changed page into the shared-memory buffer at the spot in the
// command stream where a draw first asks for it, which costs a state change of the one buffer
// every draw reads from (read -> copy destination -> read) in the middle of the draws. A copy
// may instead run before the whole submission when no earlier reader of the same submission can
// tell the difference:
//   - nobody in this submission has read the page yet, or
//   - the bytes earlier readers asked for are the same in the new copy as in the copy made
//     earlier in this submission (the game appended to the page; it did not rewrite what was
//     drawn), and
//   - the card itself has not written the page in this submission, and
//   - no copy of the page in this submission stayed in place (a later moved copy would run
//     before it and be overwritten by the older bytes).
// Anything else stays where it is, as before.
//
// Pure bookkeeping, no graphics API: tests/dk_upload_hoist_test.cpp runs it against a model of
// the buffer.

#pragma once

#include <cstdint>
#include <cstring>
#include <memory>
#include <unordered_set>
#include <vector>

namespace rex::graphics {

class DkUploadHoist {
 public:
  enum class Verdict : uint8_t {
    kHoist = 0,             // may run before the submission
    kInlinePinned,          // the card wrote it, or an earlier copy stayed in place
    kInlineReadNoCopy,      // read earlier in this submission, nothing to compare with
    kInlineChanged,         // bytes an earlier reader asked for are different now
    kCount,
  };

  void Initialize(uint32_t page_count, uint32_t page_size_log2) {
    page_size_log2_ = page_size_log2;
    pages_.assign(page_count, Page{});
    stamp_ = 1;
    all_pinned_ = false;
    seen_reads_.clear();
    shadow_chunk_ = 0;
    shadow_used_ = 0;
  }

  bool initialized() const { return !pages_.empty(); }

  // A new submission: nothing has been read, copied or written yet.
  void BeginSubmission() {
    if (++stamp_ == 0) {
      for (Page& page : pages_) {
        page = Page{};
      }
      stamp_ = 1;
    }
    all_pinned_ = false;
    seen_reads_.clear();
    shadow_chunk_ = 0;
    shadow_used_ = 0;
  }

  // Something in this submission reads [start, start + length) of the buffer. Call it AFTER the
  // uploads that request caused were classified: the reader's own range must not count against
  // its own upload.
  void NoteRead(uint32_t start, uint32_t length) {
    if (!length || pages_.empty()) {
      return;
    }
    uint64_t key = (uint64_t(start) << 32) | length;
    if (!seen_reads_.insert(key).second) {
      return;  // the same range again: the covered bytes cannot grow
    }
    uint32_t page_size = uint32_t(1) << page_size_log2_;
    uint64_t end = uint64_t(start) + length;
    uint32_t page_first = start >> page_size_log2_;
    uint32_t page_last = uint32_t((end - 1) >> page_size_log2_);
    if (page_last >= pages_.size()) {
      page_last = uint32_t(pages_.size()) - 1;
    }
    for (uint32_t p = page_first; p <= page_last; ++p) {
      Page& page = Touch(p);
      uint64_t page_start = uint64_t(p) << page_size_log2_;
      uint32_t lo = start > page_start ? uint32_t(start - page_start) : 0;
      uint32_t hi = end < page_start + page_size ? uint32_t(end - page_start) : page_size;
      if (page.read_lo >= page.read_hi) {
        page.read_lo = lo;
        page.read_hi = hi;
      } else {
        if (lo < page.read_lo) page.read_lo = lo;
        if (hi > page.read_hi) page.read_hi = hi;
      }
    }
  }

  // The card writes [start, start + length) in this submission (a resolve, a memory export).
  void NoteGpuWrite(uint32_t start, uint32_t length) {
    if (!length || pages_.empty()) {
      return;
    }
    uint64_t end = uint64_t(start) + length;
    uint32_t page_first = start >> page_size_log2_;
    uint32_t page_last = uint32_t((end - 1) >> page_size_log2_);
    if (page_last >= pages_.size()) {
      page_last = uint32_t(pages_.size()) - 1;
    }
    if (page_first == 0 && page_last == uint32_t(pages_.size()) - 1) {
      all_pinned_ = true;
      return;
    }
    for (uint32_t p = page_first; p <= page_last; ++p) {
      Touch(p).pinned = true;
    }
  }

  // May the copy of this page about to be made run before the submission? `snapshot` is the
  // page's bytes exactly as they will be copied, or null when no stable copy was kept.
  Verdict Classify(uint32_t page_index, const uint8_t* snapshot) {
    if (all_pinned_) {
      return Verdict::kInlinePinned;
    }
    Page& page = Touch(page_index);
    if (page.pinned) {
      return Verdict::kInlinePinned;
    }
    if (page.read_lo >= page.read_hi) {
      return Verdict::kHoist;
    }
    if (!page.shadow || !snapshot) {
      return Verdict::kInlineReadNoCopy;
    }
    if (!std::memcmp(page.shadow + page.read_lo, snapshot + page.read_lo,
                     page.read_hi - page.read_lo)) {
      return Verdict::kHoist;
    }
    return Verdict::kInlineChanged;
  }

  // The copy was made. `shadow` = the bytes kept for later comparisons (null = none kept).
  void NoteUploaded(uint32_t page_index, const uint8_t* shadow, bool stayed_in_place) {
    Page& page = Touch(page_index);
    page.shadow = shadow;
    if (stayed_in_place) {
      page.pinned = true;
    }
  }

  // Memory that stays put until the next BeginSubmission. Null when `bytes` is larger than one
  // chunk (the caller then keeps no copy).
  uint8_t* ShadowAlloc(uint32_t bytes) {
    if (bytes > kShadowChunkBytes) {
      return nullptr;
    }
    if (shadow_chunk_ < shadow_chunks_.size() && shadow_used_ + bytes > kShadowChunkBytes) {
      ++shadow_chunk_;
      shadow_used_ = 0;
    }
    if (shadow_chunk_ >= shadow_chunks_.size()) {
      if (shadow_chunks_.size() >= kShadowChunksMax) {
        return nullptr;
      }
      shadow_chunks_.emplace_back(new uint8_t[kShadowChunkBytes]);
      shadow_used_ = 0;
    }
    uint8_t* result = shadow_chunks_[shadow_chunk_].get() + shadow_used_;
    shadow_used_ += bytes;
    return result;
  }

  static constexpr uint32_t kShadowChunkBytes = 1u << 20;  // 1 MB
  static constexpr uint32_t kShadowChunksMax = 64;         // at most 64 MB kept a submission

 private:
  struct Page {
    uint32_t stamp = 0;
    uint32_t read_lo = 0;  // bytes [read_lo, read_hi) of the page were asked for by a reader
    uint32_t read_hi = 0;
    bool pinned = false;
    const uint8_t* shadow = nullptr;
  };

  Page& Touch(uint32_t page_index) {
    Page& page = pages_[page_index];
    if (page.stamp != stamp_) {
      page = Page{};
      page.stamp = stamp_;
    }
    return page;
  }

  std::vector<Page> pages_;
  uint32_t page_size_log2_ = 12;
  uint32_t stamp_ = 1;
  bool all_pinned_ = false;
  std::unordered_set<uint64_t> seen_reads_;
  std::vector<std::unique_ptr<uint8_t[]>> shadow_chunks_;
  size_t shadow_chunk_ = 0;
  uint32_t shadow_used_ = 0;
};

}  // namespace rex::graphics
