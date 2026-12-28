"""SDK patch 25 (The Darkness VR, DRK-073): live switches for the drawing thread, and the time of its hand-over to Direct3D.

The game program may export
    uint32_t dk_layer_switches()                            asked once per submission
        bit 0 (1)  fast requests: a memory range whose pages are all in step is answered without a list and without the lock
        bit 1 (2)  not used (was: a caught write throws away only the page written; 14 times the caught writes, 3 % slower)
    void dk_layer_submit(const uint64_t* v, uint32_t n)     told once per submission:
        v[0] ns waiting for new pipelines, v[1] ns playing our list into the real command list, v[2] ns closing it,
        v[3] ns giving it to the queue and signalling, v[4] memory requests, v[5] of those answered the fast way,
        v[6] pages copied up to the card, v[7] of those, pages that held the same bytes at their last copy (bit 2 only),
        v[8] writes of the game that were caught, v[9] pages whose bytes changed with no write caught (bits 2 and 3)
        bit 3 (8)  keep pages: with the SDK's clear_memory_page_state on (its default) every page the game program filled counts as
                   stale after EVERY frame and is copied up again; with this bit only one 32nd of the memory does per
                   frame, in turns, so a write that was not caught heals within 32 frames.
        bit 2 (4)  look: every page copied up is hashed and counted; when the bit goes off, "layer-pages.txt" (copies and
                   same-as-before copies per 64 KB of the game's memory) is written in the working folder. Testing only.
A program without the exports changes nothing. The library's map file (functions by address) is written beside the DLL.

Applies to the ReXGlue SDK v0.10.0 tree that already carries patches 04 to 24. Each replacement must
match exactly once; the script stops without writing anything if one does not.
Usage: python apply.py <sdk root> [--undo]     (--undo takes exactly these edits out again)
"""
import io
import os
import shutil
import sys

root = sys.argv[1].rstrip("/\\")
edits = []


def edit(path, old, new):
    edits.append((path, old, new))


H = "include/rex/graphics/d3d12/command_processor.h"
C = "src/graphics/d3d12/command_processor.cpp"
SH = "include/rex/graphics/shared_memory.h"
SC = "src/graphics/shared_memory.cpp"
M = "src/graphics/CMakeLists.txt"
DH = "include/rex/graphics/d3d12/shared_memory.h"
DC = "src/graphics/d3d12/shared_memory.cpp"

edit(H,
     '''  uint64_t dk_mono_skipped_copies_ = 0;
''',
     '''  uint64_t dk_mono_skipped_copies_ = 0;
  // DK (SDK patch 25): the game program's switches, asked once per submission, and the times it is told.
  void DkLayerAsk();
  void DkLayerTell(const uint64_t* ticks);  // 5 clock readings round the hand-over to Direct3D
''')

edit(C,
     '''void D3D12CommandProcessor::DkLedgerSwap() {
''',
     '''// DK (SDK patch 25)
void D3D12CommandProcessor::DkLayerAsk() {
  using SwitchesFn = uint32_t (*)();
  static const SwitchesFn switches = [] {
    HMODULE exe = GetModuleHandleW(nullptr);
    return exe ? reinterpret_cast<SwitchesFn>(
                     reinterpret_cast<void*>(GetProcAddress(exe, "dk_layer_switches")))
               : nullptr;
  }();
  shared_memory_->DkSetSwitches(switches ? switches() : 0u);
}

void D3D12CommandProcessor::DkLayerTell(const uint64_t* ticks) {
  using SubmitFn = void (*)(const uint64_t* v, uint32_t n);
  static const SubmitFn submit = [] {
    HMODULE exe = GetModuleHandleW(nullptr);
    return exe ? reinterpret_cast<SubmitFn>(
                     reinterpret_cast<void*>(GetProcAddress(exe, "dk_layer_submit")))
               : nullptr;
  }();
  if (!submit) {
    return;
  }
  uint64_t v[10];
  for (int i = 0; i < 4; ++i) {
    v[i] = ticks[i + 1] - ticks[i];
  }
  shared_memory_->DkTakeRequestCounts(&v[4], &v[5]);
  shared_memory_->DkTakePageCounts(&v[6], &v[7], &v[8], &v[9]);
  submit(v, 10);
}

void D3D12CommandProcessor::DkLedgerSwap() {
''')

edit(C,
     '''    shared_memory_->DkHoistBeginSubmission();  // DK (SDK patch 22)
''',
     '''    DkLayerAsk();                              // DK (SDK patch 25)
    shared_memory_->DkHoistBeginSubmission();  // DK (SDK patch 22)
''')

edit(C,
     '''    pipeline_cache_->EndSubmission();

    // Submit barriers now because''',
     '''    uint64_t dk_ticks[5];  // DK (SDK patch 25)
    dk_ticks[0] = DkLedgerTicks();
    pipeline_cache_->EndSubmission();
    dk_ticks[1] = DkLedgerTicks();

    // Submit barriers now because''')

edit(C,
     '''    deferred_command_list_.Execute(command_list_, command_list_1_);
    command_list_->Close();
    ID3D12CommandList* execute_command_lists[] = {command_list_};
''',
     '''    deferred_command_list_.Execute(command_list_, command_list_1_);
    dk_ticks[2] = DkLedgerTicks();
    command_list_->Close();
    dk_ticks[3] = DkLedgerTicks();
    ID3D12CommandList* execute_command_lists[] = {command_list_};
''')

edit(C,
     '''    direct_queue->Signal(submission_fence_, submission_current_++);
''',
     '''    direct_queue->Signal(submission_fence_, submission_current_++);
    dk_ticks[4] = DkLedgerTicks();
    DkLayerTell(dk_ticks);  // DK (SDK patch 25)
''')

edit(SH,
     '''  void RangeWrittenByGpu(uint32_t start, uint32_t length);
''',
     '''  void RangeWrittenByGpu(uint32_t start, uint32_t length);

  // DK (SDK patch 25): bit 0 = requests answered without list and lock when every page is in step,
  // bit 2 = look, bit 3 = keep pages from frame to frame. Set by the drawing thread once per submission.
  void DkSetSwitches(uint32_t switches) {
    dk_switches_.store(switches, std::memory_order_relaxed);
  }
  // Requests since the last call, and how many were answered the fast way (drawing thread only).
  void DkTakeRequestCounts(uint64_t* requests, uint64_t* fast) {
    *requests = dk_requests_;
    *fast = dk_requests_fast_;
    dk_requests_ = dk_requests_fast_ = 0;
  }
  // Pages copied up since the last call, those with the bytes of their last copy (only while looking), writes caught.
  void DkTakePageCounts(uint64_t* pages, uint64_t* same, uint64_t* caught, uint64_t* missed) {
    *missed = dk_pages_missed_;
    dk_pages_missed_ = 0;
    *pages = dk_pages_;
    *same = dk_pages_same_;
    *caught = dk_caught_.exchange(0, std::memory_order_relaxed);
    dk_pages_ = dk_pages_same_ = 0;
  }
''')

edit(SH,
     ''' private:
  memory::Memory& memory_;
''',
     ''' private:
  uint64_t dk_requests_ = 0;  // DK (SDK patch 25)
  uint64_t dk_requests_fast_ = 0;
  std::atomic<uint64_t> dk_caught_{0};

 protected:
  std::atomic<uint32_t> dk_switches_{0};
  uint64_t dk_pages_ = 0;
  uint64_t dk_pages_same_ = 0;
  uint64_t dk_pages_missed_ = 0;
  // Pages (a bit each) of one 64-page block that are in step by the book: how many hold other bytes than were copied up?
  virtual uint64_t DkCountChanged(uint32_t block, uint64_t pages) { return 0; }

 private:
  uint32_t dk_slice_ = 0;
  memory::Memory& memory_;
''')

edit(SH,
     '''#include <cstdint>
#include <mutex>
''',
     '''#include <atomic>
#include <cstdint>
#include <mutex>
''')

edit(SC,
     '''  std::pair<uint32_t, uint32_t> range(start, length);
  return RequestRanges(&range, 1);
''',
     '''  ++dk_requests_;
  // DK (SDK patch 25): nearly every request asks for pages that are already in step. A page is only
  // ever marked so after its host memory was allocated, so nothing else is left to do for it.
  if ((dk_switches_.load(std::memory_order_relaxed) & 1u) && length && start < kBufferSize &&
      kBufferSize - start >= length &&
      DkAllPagesValid(system_page_flags_valid_.data(), start >> page_size_log2_,
                      (start + length - 1) >> page_size_log2_)) {
    if (dk_hoist_on_) {
      dk_hoist_.NoteRead(start, length);
    }
    ++dk_requests_fast_;
    return true;
  }
  std::pair<uint32_t, uint32_t> range(start, length);
  return RequestRanges(&range, 1);
''')

edit(SC,
     '''#include <rex/graphics/shared_memory.h>
''',
     '''#include <rex/graphics/dk_page_check.h>
#include <rex/graphics/shared_memory.h>
''')

edit(SC,
     '''  auto global_lock = global_critical_region_.Acquire();

  // Pages that are valid only because the CPU uploaded them lose their valid
  // bit here, so the next frame re-reads them from guest memory.
''',
     '''  auto global_lock = global_critical_region_.Acquire();

  const uint32_t dk_switches = dk_switches_.load(std::memory_order_relaxed);
  if (dk_switches & 8u) {  // DK (SDK patch 25): a 32nd of the memory per frame, in turns
    constexpr uint32_t kSlices = 32;
    dk_slice_ = (dk_slice_ + 1) % kSlices;
    for (size_t i = dk_slice_; i < system_page_flags_valid_.size(); i += kSlices) {
      if (dk_switches & 4u) {
        dk_pages_missed_ += DkCountChanged(
            uint32_t(i), system_page_flags_valid_[i] & ~system_page_flags_valid_and_gpu_written_[i]);
      }
      system_page_flags_valid_[i] = system_page_flags_valid_and_gpu_written_[i];
    }
    return;
  }

  // Pages that are valid only because the CPU uploaded them lose their valid
  // bit here, so the next frame re-reads them from guest memory.
''')

edit(SC,
     '''  uint32_t physical_address_last = physical_address_start + (length - 1);

  uint32_t page_first = physical_address_start >> page_size_log2_;
''',
     '''  uint32_t physical_address_last = physical_address_start + (length - 1);
  dk_caught_.fetch_add(1, std::memory_order_relaxed);  // DK (SDK patch 25)

  uint32_t page_first = physical_address_start >> page_size_log2_;
''')

edit(DH,
     '''  struct DkHoistedCopy {
''',
     '''  // DK (SDK patch 25): the page look (switch bit 2), the drawing thread only.
  void DkLookAtPages(uint32_t page_first, uint32_t page_count);
  void DkLookWrite();
  uint64_t DkCountChanged(uint32_t block, uint64_t pages) override;
  std::vector<uint64_t> dk_page_hash_;       // of each page's last copy; 0 = not copied while looking
  std::vector<uint32_t> dk_heat_, dk_heat_same_;  // copies per 64 KB
  std::unordered_map<uint32_t, std::vector<uint8_t>> dk_page_bytes_;  // each page as it was copied up, while looking

  struct DkHoistedCopy {
''')

edit(DH,
     '''#include <vector>
''',
     '''#include <unordered_map>
#include <vector>
''')

edit(DC,
     '''#include <rex/ui/d3d12/d3d12_util.h>
''',
     '''#include <rex/ui/d3d12/d3d12_util.h>

#include <xxhash.h>  // DK (SDK patch 25)
''')

edit(DC,
     '''void D3D12SharedMemory::DkHoistBeginSubmission() {
''',
     '''// DK (SDK patch 25)
void D3D12SharedMemory::DkLookAtPages(uint32_t page_first, uint32_t page_count) {
  constexpr uint32_t kHeatLog2 = 16;
  if (dk_page_hash_.empty()) {
    dk_page_hash_.assign(kBufferSize >> page_size_log2(), 0);
    dk_heat_.assign(kBufferSize >> kHeatLog2, 0);
    dk_heat_same_.assign(kBufferSize >> kHeatLog2, 0);
  }
  for (uint32_t p = page_first; p < page_first + page_count; ++p) {
    uint64_t hash = XXH3_64bits(memory().TranslatePhysical(p << page_size_log2()),
                                size_t(1) << page_size_log2()) | 1u;
    uint32_t heat = p >> (kHeatLog2 - page_size_log2());
    ++dk_heat_[heat];
    if (dk_page_hash_[p] == hash) {
      ++dk_pages_same_;
      ++dk_heat_same_[heat];
    }
    dk_page_hash_[p] = hash;
    const uint8_t* bytes = memory().TranslatePhysical(p << page_size_log2());
    dk_page_bytes_[p].assign(bytes, bytes + (size_t(1) << page_size_log2()));
  }
}

uint64_t D3D12SharedMemory::DkCountChanged(uint32_t block, uint64_t pages) {
  uint64_t changed = 0;
  for (uint32_t bit = 0; bit < 64 && !dk_page_hash_.empty(); ++bit) {
    const uint32_t p = block * 64 + bit;
    if (!((pages >> bit) & 1) || !dk_page_hash_[p]) {
      continue;
    }
    const uint64_t hash = XXH3_64bits(memory().TranslatePhysical(p << page_size_log2()),
                                      size_t(1) << page_size_log2()) | 1u;
    if (hash != dk_page_hash_[p]) {
      ++changed;
      // Which words differ, in the game's byte order: a fence value reads quite unlike a moved vertex.
      const uint8_t* now = memory().TranslatePhysical(p << page_size_log2());
      const std::vector<uint8_t>& then = dk_page_bytes_[p];
      uint32_t words = 0, first = 0, last = 0;
      char text[128] = {};
      size_t used = 0;
      for (uint32_t at = 0; at < then.size(); at += 4) {
        if (std::memcmp(now + at, then.data() + at, 4)) {
          first = words++ ? first : at;
          last = at;
          if (words <= 3) {
            used += std::snprintf(text + used, sizeof(text) - used, " %03X:%02X%02X%02X%02X>%02X%02X%02X%02X", at,
                                  then[at], then[at + 1], then[at + 2], then[at + 3], now[at], now[at + 1],
                                  now[at + 2], now[at + 3]);
          }
        }
      }
      REXGPU_INFO("DK keep pages: physical {:08X} changed and no write was caught: {} words, {:03X} to {:03X}:{}",
                  p << page_size_log2(), words, first, last, text);
    }
  }
  return changed;
}

void D3D12SharedMemory::DkLookWrite() {
  if (std::FILE* f = std::fopen("layer-pages.txt", "w")) {
    std::fprintf(f, "physical,copies,same\\n");
    for (size_t i = 0; i < dk_heat_.size(); ++i) {
      if (dk_heat_[i]) {
        std::fprintf(f, "%08X,%u,%u\\n", uint32_t(i << 16), dk_heat_[i], dk_heat_same_[i]);
      }
    }
    std::fclose(f);
  }
  dk_page_hash_.clear();
  dk_page_bytes_.clear();
}

void D3D12SharedMemory::DkHoistBeginSubmission() {
  if (!dk_page_hash_.empty() && !(dk_switches_.load(std::memory_order_relaxed) & 4u)) {
    DkLookWrite();
  }
''')

edit(DC,
     '''    dk_stats_.pages_stayed[1] += dk_stats_range.second;
    ++dk_stats_.copies_inline;
  }
''',
     '''    dk_stats_.pages_stayed[1] += dk_stats_range.second;
    ++dk_stats_.copies_inline;
    dk_pages_ += dk_stats_range.second;  // DK (SDK patch 25)
  }
''')

edit(DC,
     '''      upload_range_start += upload_buffer_pages;
      upload_range_length -= upload_buffer_pages;
    }
  }
  return true;
}

}  // namespace rex::graphics::d3d12
''',
     '''      upload_range_start += upload_buffer_pages;
      upload_range_length -= upload_buffer_pages;
    }
  }
  // DK (SDK patch 25): hashed only now, when the pages are marked in step: a write from here on is caught. (Hashed
  // before the mark, a write in between looked like one that was missed: 4 false ones in 25 s, 2026-12-28.)
  if (dk_switches_.load(std::memory_order_relaxed) & 4u) {
    for (const auto& dk_range : upload_page_ranges) {
      DkLookAtPages(dk_range.first, dk_range.second);
    }
  }
  return true;
}

}  // namespace rex::graphics::d3d12
''')

edit(M,
     '''target_compile_options(rexgpu-xenos PRIVATE -Wno-unused-variable)
''',
     '''target_compile_options(rexgpu-xenos PRIVATE -Wno-unused-variable)
if(WIN32)
    target_link_options(rexgpu-xenos PRIVATE "SHELL:-Xlinker /MAP")  # DK (patch 25): functions by address, for the sampler
endif()
''')

loaded = {}
if "--undo" in sys.argv:
    edits = [(path, new, old) for path, old, new in reversed(edits)]
for path, old, new in edits:
    full = os.path.join(root, path)
    if full not in loaded:
        with io.open(full, "r", encoding="utf-8", newline="") as f:
            loaded[full] = f.read()
    text = loaded[full]
    crlf = old not in text   # a file may hold both kinds of line ends: the block itself decides
    o, n = (old.replace("\n", "\r\n"), new.replace("\n", "\r\n")) if crlf else (old, new)
    count = text.count(o)
    if count != 1:
        print("STOP: %s: a block was found %d times, wanted once:\n%s" % (path, count, old[:200]))
        sys.exit(1)
    loaded[full] = text.replace(o, n)
for full, text in loaded.items():
    with io.open(full, "w", encoding="utf-8", newline="") as f:
        f.write(text)
    print("edited", full)
shutil.copyfile(os.path.join(os.path.dirname(os.path.abspath(__file__)), "dk_page_check.h"),
                os.path.join(root, "include/rex/graphics/dk_page_check.h"))
print("%d edits in %d files" % (len(edits), len(loaded)))
