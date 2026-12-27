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

// The game's side (b114): mono.game 1 = the game does not BUILD the side views for those frames (needs mono.on).
int32_t g_game = [] { const char* e = std::getenv("DK_MONO_GAME"); return e ? std::atoi(e) : 0; }();
uint32_t g_game_skips = 0, g_game_builds = 0;
dkmono::Builds g_builds;                       // the game thread only
std::atomic<uint32_t> g_built_seq[dkmono::kBuiltSlots];   // sequence numbers of packets with side views built
std::atomic<bool> g_live{false};               // such a packet has been played since the last filler

dkmono::Settings Now() {
  dkmono::Settings s;
  s.on = g_on == 1;
  s.size = g_w > 0 && g_h > 0 ? (static_cast<uint32_t>(g_w) << 16) | (static_cast<uint32_t>(g_h) & 0xFFFFu) : 0u;
  s.every = g_every > 1 ? g_every : 1;
  return s;
}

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
  bridge_var("mono.game", BRIDGE_I32, &g_game, 1, "1 = the game itself does not build the side views for those frames (with mono.on; DK_MONO_GAME); 0 = only the drawing layer skips them");
  bridge_var("mono.game_skips", BRIDGE_U32, &g_game_skips, 0, "calls of the game's side-view builder left out");
  bridge_var("mono.game_builds", BRIDGE_U32, &g_game_builds, 0, "calls of it that built at least one side view");
  bridge_var("mono.frames", BRIDGE_U32, &g_frames, 0, "frames told to leave the side picture out");
  bridge_var("mono.asked", BRIDGE_U32, &g_asked, 0, "frames the drawing thread asked about");
  bridge_var("mono.missed", BRIDGE_U32, &g_missed, 0, "of those, frames with no entry (drawn in full)");
}

void NotePlay(uint64_t swap_index, int eye, uint32_t seq) {
  const Settings s = Now();
  if (eye < 0) g_live.store(false, std::memory_order_relaxed);
  else if (seq != 0u && g_built_seq[seq % kBuiltSlots].load(std::memory_order_relaxed) == seq) g_live.store(true, std::memory_order_relaxed);
  // With the game's side on, the game thread has already decided what each packet holds: the drawing layer leaves
  // every draw it gets alone (two counts of pairs, one here and one there, must not both skip the same picture).
  const uint32_t asked = g_pairs.Play(eye, seq, s);
  const uint32_t pitch = g_game == 1 ? 0u : asked;
  Slot& slot = g_slots[swap_index % kSlots];
  slot.pitch.store(pitch, std::memory_order_relaxed);
  slot.tag.store(Tag(swap_index), std::memory_order_release);
}

bool SkipBuild(int eye, uint32_t seq) {
  Settings s = Now();
  s.on = s.on && g_game == 1;
  const bool skip = g_builds.Skip(eye, seq, g_live.load(std::memory_order_relaxed), s);
  if (skip) ++g_game_skips;
  return skip;
}

void NoteBuilt(uint32_t seq, bool any) {
  g_builds.Built(seq, any);
  if (!any) return;
  ++g_game_builds;
  g_built_seq[seq % kBuiltSlots].store(seq, std::memory_order_relaxed);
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
