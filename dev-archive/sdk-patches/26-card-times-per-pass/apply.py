"""SDK patch 26 (The Darkness VR, DRK-073): the graphics card's own time per pass.

While a pass ledger (patch 23) is recorded, a Direct3D time-stamp query goes into the command list where
each pass starts and stops, at each resolve and at each swap. When the card has answered, the stamps are
written to "<ledger file minus .tsv>.card.tsv". Off unless the request file asks for it: its text becomes
"<frames> <draw lines 0|1> <tag> <card mode>", card mode 0 off (the default), 1 only the swaps, 2 every
pass and resolve. With the mode 0 or left out nothing is made (no query heap, no buffer) and no command is
added; a program that never sets DK_PASS_LEDGER does one pointer test per swap, as before.

New files (beside this script in the repo): include/rex/graphics/dk_card_times.h,
tests/dk_card_times_test.cpp.
Applies to the ReXGlue SDK v0.10.0 tree that already carries patches 04 to 25. Each replacement must match
exactly once; the script stops without writing anything if one does not.
Usage: python apply.py <sdk root> [--undo]     (--undo takes exactly these edits out again)
"""
import io
import os
import shutil
import sys

root = sys.argv[1].rstrip("/\\")
here = os.path.dirname(os.path.abspath(__file__))
edits = []


def edit(path, old, new):
    edits.append((path, old, new))


L = "include/rex/graphics/dk_pass_ledger.h"
H = "include/rex/graphics/d3d12/command_processor.h"
C = "src/graphics/d3d12/command_processor.cpp"
R = "src/graphics/d3d12/render_target_cache.cpp"

# --- the ledger: say whether a pass is open (a stamp belongs to an open pass only) --------------
edit(L,
     '''  bool recording() const { return recording_; }
''',
     '''  bool recording() const { return recording_; }
  bool pass_open() const { return recording_ && open_; }  // SDK patch 26
''')

# --- the command processor's header ---------------------------------------------------------------
edit(H,
     '''#include <rex/graphics/dk_pass_ledger.h>
''',
     '''#include <rex/graphics/dk_card_times.h>
#include <rex/graphics/dk_pass_ledger.h>
''')
edit(H,
     '''  static uint64_t DkLedgerTicks();

 private:
  void DkLedgerSwap();
''',
     '''  static uint64_t DkLedgerTicks();
  // DK (SDK patch 26): a time stamp of the card's own, here in the command list, for the ledger's
  // newest record. Does nothing unless the request asked for card times.
  void DkCardStamp(char kind);

 private:
  void DkLedgerSwap();
  bool DkCardSetup();
  void DkCardResolve();
  void DkCardRead();
''')
edit(H,
     '''  char dk_ledger_tag_[64] = {};
''',
     '''  char dk_ledger_tag_[64] = {};
  DkCardTimes dk_card_;
  Microsoft::WRL::ComPtr<ID3D12QueryHeap> dk_card_heap_;
  Microsoft::WRL::ComPtr<ID3D12Resource> dk_card_buffer_;
  uint64_t dk_card_resolve_submission_ = 0;  // not 0: the stamps wait for the card's answer
  std::string dk_card_out_;
''')

# --- the command processor -----------------------------------------------------------------------
edit(C,
     '''  dk_pass_open_ = false;
  if (dk_ledger_.recording()) {
    dk_ledger_.ClosePass(DkLedgerTicks());
  }
  PopDebugMarker();
}
''',
     '''  dk_pass_open_ = false;
  if (dk_ledger_.recording()) {
    if (dk_ledger_.pass_open()) {
      DkCardStamp('E');  // SDK patch 26
    }
    dk_ledger_.ClosePass(DkLedgerTicks());
  }
  PopDebugMarker();
}

// DK (SDK patch 26): the card's own time stamps, see dk_card_times.h.
bool D3D12CommandProcessor::DkCardSetup() {
  if (dk_card_heap_ && dk_card_buffer_) {
    return true;
  }
  ID3D12Device* device = GetD3D12Provider().GetDevice();
  D3D12_QUERY_HEAP_DESC heap_desc = {};
  heap_desc.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
  heap_desc.Count = DkCardTimes::kCapacity;
  if (FAILED(device->CreateQueryHeap(&heap_desc, IID_PPV_ARGS(&dk_card_heap_)))) {
    REXGPU_ERROR("card times: no time-stamp query heap");
    dk_card_heap_.Reset();
    return false;
  }
  D3D12_HEAP_PROPERTIES heap_properties = {};
  heap_properties.Type = D3D12_HEAP_TYPE_READBACK;
  D3D12_RESOURCE_DESC buffer_desc = {};
  buffer_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
  buffer_desc.Width = UINT64(DkCardTimes::kCapacity) * sizeof(uint64_t);
  buffer_desc.Height = 1;
  buffer_desc.DepthOrArraySize = 1;
  buffer_desc.MipLevels = 1;
  buffer_desc.Format = DXGI_FORMAT_UNKNOWN;
  buffer_desc.SampleDesc.Count = 1;
  buffer_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  if (FAILED(device->CreateCommittedResource(&heap_properties, D3D12_HEAP_FLAG_NONE, &buffer_desc,
                                             D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                             IID_PPV_ARGS(&dk_card_buffer_)))) {
    REXGPU_ERROR("card times: no read-back buffer");
    dk_card_heap_.Reset();
    dk_card_buffer_.Reset();
    return false;
  }
  return true;
}

void D3D12CommandProcessor::DkCardStamp(char kind) {
  if (dk_card_.mode() == DkCardTimes::kModeOff || !dk_card_heap_) {
    return;
  }
  const auto& frames = dk_ledger_.frames();
  uint32_t frame = frames.empty() ? 0 : uint32_t(frames.size() - 1);
  uint32_t seq = 0;
  if (kind == 'F') {
    if (!dk_ledger_.recording()) {
      frame = uint32_t(frames.size());  // the stamp that ends the last frame
    }
  } else if (!frames.empty() && !frames.back().records.empty()) {
    seq = frames.back().records.back().seq;
  }
  int slot = dk_card_.Add(kind, frame, seq, submission_current_);
  if (slot >= 0) {
    deferred_command_list_.D3DEndQuery(dk_card_heap_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, UINT(slot));
  }
}

// The recording has ended: ask the card to copy its answers out, and note which hand-over holds
// that request. DkCardRead takes them once that hand-over is done.
void D3D12CommandProcessor::DkCardResolve() {
  if (dk_card_.mode() == DkCardTimes::kModeOff || !dk_card_heap_ || dk_card_.count() == 0) {
    dk_card_.End();
    return;
  }
  deferred_command_list_.D3DResolveQueryData(dk_card_heap_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0,
                                             dk_card_.count(), dk_card_buffer_.Get(), 0);
  dk_card_resolve_submission_ = submission_current_;
}

void D3D12CommandProcessor::DkCardRead() {
  if (submission_completed_ < dk_card_resolve_submission_) {
    return;
  }
  dk_card_resolve_submission_ = 0;
  uint64_t frequency = 0;
  GetD3D12Provider().GetDirectQueue()->GetTimestampFrequency(&frequency);
  D3D12_RANGE read_range = {0, SIZE_T(dk_card_.count()) * sizeof(uint64_t)};
  void* mapping = nullptr;
  if (FAILED(dk_card_buffer_->Map(0, &read_range, &mapping)) || mapping == nullptr) {
    REXGPU_ERROR("card times: the answers could not be read");
    dk_card_.End();
    return;
  }
  char note[96];
  std::snprintf(note, sizeof(note), "tag %s", dk_ledger_tag_[0] ? dk_ledger_tag_ : "-");
  std::string text = dk_card_.ToText(static_cast<const uint64_t*>(mapping), frequency, note);
  D3D12_RANGE written_range = {0, 0};
  dk_card_buffer_->Unmap(0, &written_range);
  dk_card_.End();
  std::FILE* file = std::fopen(dk_card_out_.c_str(), "wb");
  if (file) {
    std::fwrite(text.data(), 1, text.size(), file);
    std::fclose(file);
    REXGPU_INFO("card times written: {} ({} bytes)", dk_card_out_, text.size());
  } else {
    REXGPU_ERROR("card times: could not write {}", dk_card_out_);
  }
}
''')
edit(C,
     '''  if (path == nullptr) {
    return;
  }
  if (dk_ledger_.armed()) {
    if (!dk_ledger_.Swap(sbs_swap_eye_, sbs_swap_serial_, DkLedgerTicks())) {
      return;
    }
''',
     '''  if (path == nullptr) {
    return;
  }
  if (dk_card_resolve_submission_ != 0) {  // SDK patch 26: the last recording's stamps
    DkCardRead();
    return;
  }
  if (dk_ledger_.armed()) {
    bool dk_ledger_finished = dk_ledger_.Swap(sbs_swap_eye_, sbs_swap_serial_, DkLedgerTicks());
    DkCardStamp('F');  // SDK patch 26: every swap of a recording, its last one too
    if (!dk_ledger_finished) {
      return;
    }
    DkCardResolve();
''')
edit(C,
     '''    std::string out = path;
    if (dk_ledger_tag_[0]) {
      out += ".";
      out += dk_ledger_tag_;
      out += ".tsv";
    }
''',
     '''    std::string out = path;
    if (dk_ledger_tag_[0]) {
      out += ".";
      out += dk_ledger_tag_;
      dk_card_out_ = out + ".card.tsv";
      out += ".tsv";
    } else {
      dk_card_out_ = out + ".card.tsv";
    }
''')
edit(C,
     '''  char tag[64] = {};
  std::sscanf(text, "%u %u %63s", &frames, &draw_lines, tag);
''',
     '''  char tag[64] = {};
  unsigned card_mode = 0;  // SDK patch 26: the fourth word, 0 when left out
  std::sscanf(text, "%u %u %63s %u", &frames, &draw_lines, tag, &card_mode);
''')
edit(C,
     '''  dk_ledger_.Arm(frames ? frames : 4, draw_lines != 0);
''',
     '''  dk_ledger_.Arm(frames ? frames : 4, draw_lines != 0);
  dk_card_.Begin(card_mode != 0 && DkCardSetup() ? card_mode : 0);
  if (card_mode != 0) {
    REXGPU_INFO("card times asked for: mode {}", dk_card_.mode());
  }
''')
edit(C,
     '''    dk_ledger_.BeginPass(key, uint32_t(rb_surface_info.surface_pitch),
                         UINT32_C(1) << uint32_t(rb_surface_info.msaa_samples),
                         normalized_color_mask == 0, DkLedgerTicks());
  }
''',
     '''    dk_ledger_.BeginPass(key, uint32_t(rb_surface_info.surface_pitch),
                         UINT32_C(1) << uint32_t(rb_surface_info.msaa_samples),
                         normalized_color_mask == 0, DkLedgerTicks());
    if (dk_ledger_.pass_open()) {
      DkCardStamp('B');  // SDK patch 26
    }
  }
''')
edit(C,
     '''  ShutdownOcclusionQueryResources();

  ui::d3d12::util::ReleaseAndNull(readback_buffer_);
''',
     '''  ShutdownOcclusionQueryResources();
  dk_card_.End();  // SDK patch 26
  dk_card_resolve_submission_ = 0;
  dk_card_heap_.Reset();
  dk_card_buffer_.Reset();

  ui::d3d12::util::ReleaseAndNull(readback_buffer_);
''')

# --- the render target cache: the stamp of each resolve ------------------------------------------
edit(R,
     '''        resolve_info.IsClearingDepth(), D3D12CommandProcessor::DkLedgerTicks());
  }
''',
     '''        resolve_info.IsClearingDepth(), D3D12CommandProcessor::DkLedgerTicks());
    command_processor_.DkCardStamp('R');  // SDK patch 26
  }
''')

loaded = {}
undo = "--undo" in sys.argv
if undo:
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
if not undo:
    shutil.copyfile(os.path.join(here, "dk_card_times.h"),
                    os.path.join(root, "include", "rex", "graphics", "dk_card_times.h"))
    shutil.copyfile(os.path.join(here, "dk_card_times_test.cpp"),
                    os.path.join(root, "tests", "dk_card_times_test.cpp"))
print("%d edits in %d files" % (len(edits), len(loaded)))
