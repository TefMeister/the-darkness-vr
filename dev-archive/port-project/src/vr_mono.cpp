// vr_mono.cpp -- a side picture drawn once per eye pair: the game program's half of SDK patch 24 (2026-12-27,
// DRK-073 stage 1). The rule and the measurement behind it: vr_mono_logic.h.
//
// The main thread says, when a packet starts to play (vr_probe_queue.inc, before the game issues any of its draws),
// what the frame it leads to leaves out; the drawing thread asks once per frame (dk_frame_mono_size, by the number of
// swaps issued before the frame, the count dk_sbs_swap_eye uses). The draws of a frame are issued after its play
// started, so the slot is always written before the drawing thread reaches the frame.
//
// mono.on 0 / 1 switches it live (DK_MONO=1 starts with it on), so one run can measure both.

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <cstdint>
#include <cstdlib>

#include "vr_mono.h"
#include "vr_mono_logic.h"

namespace {

int32_t g_on = [] { const char* e = std::getenv("DK_MONO"); return e ? std::atoi(e) : 0; }();
constexpr int32_t kMirrorSide = 512;          // the mansion's mirror image: a 512 x 512 viewport [measured 2026-12-27]
int32_t g_w = kMirrorSide, g_h = kMirrorSide;
int32_t g_every = [] { const char* e = std::getenv("DK_MONO_EVERY"); return e ? std::atoi(e) : 1; }();
uint32_t g_frames = 0, g_asked = 0, g_missed = 0;
dkmono::Pairs g_pairs;                         // the main thread only

struct Slot {
  std::atomic<uint64_t> tag{0};
  std::atomic<uint32_t> pitch{0};
};
Slot g_slots[dkmono::kSlots];

}  // namespace

namespace dkmono {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("mono.on", BRIDGE_I32, &g_on, 1, "1 = the second eye of an intact pair leaves the side picture out (the water's mirror image is the first eye's)");
  bridge_var("mono.w", BRIDGE_I32, &g_w, 1, "the side picture's viewport width, guest pixels (512 = the mirror image)");
  bridge_var("mono.h", BRIDGE_I32, &g_h, 1, "the side picture's viewport height");
  bridge_var("mono.every", BRIDGE_I32, &g_every, 1, "the side picture is drawn for every N-th pair only (1 = every pair; 2 = every second: mirrored things move at half the rate)");
  bridge_var("mono.frames", BRIDGE_U32, &g_frames, 0, "frames told to leave the side picture out");
  bridge_var("mono.asked", BRIDGE_U32, &g_asked, 0, "frames the drawing thread asked about");
  bridge_var("mono.missed", BRIDGE_U32, &g_missed, 0, "of those, frames with no entry (drawn in full)");
}

void NotePlay(uint64_t swap_index, int eye, uint32_t seq) {
  Settings s;
  s.on = g_on == 1;
  s.size = g_w > 0 && g_h > 0 ? (static_cast<uint32_t>(g_w) << 16) | (static_cast<uint32_t>(g_h) & 0xFFFFu) : 0u;
  s.every = g_every > 1 ? g_every : 1;
  const uint32_t pitch = g_pairs.Play(eye, seq, s);
  Slot& slot = g_slots[swap_index % kSlots];
  slot.pitch.store(pitch, std::memory_order_relaxed);
  slot.tag.store(Tag(swap_index), std::memory_order_release);
}

}  // namespace dkmono

extern "C" __declspec(dllexport) uint32_t dk_frame_mono_size(uint64_t frame_index) {
  ++g_asked;
  const Slot& slot = g_slots[frame_index % dkmono::kSlots];
  if (slot.tag.load(std::memory_order_acquire) != dkmono::Tag(frame_index)) {
    ++g_missed;
    return 0u;
  }
  const uint32_t pitch = slot.pitch.load(std::memory_order_relaxed);
  if (pitch != 0u) ++g_frames;
  return pitch;
}
