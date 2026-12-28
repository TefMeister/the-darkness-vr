// vr_layer.cpp -- the game program's half of SDK patch 25 (2026-12-28, DRK-073): savings of the drawing thread that can
// be switched while the game runs, and how long that thread spends giving its finished list to Direct3D.
//
//   layer.fast_requests 1   memory that is already in step is answered without a list and without the lock
//   layer.keep_pages 1      the game's memory stays on the card until the game writes to it (b146; 95 % of the 21 MB copied
//                           up per eye pair held the same bytes as before [measured 2026-12-28])
//
// Both are on from b150; DK_LAYER_KEEP_PAGES=0 / DK_LAYER_FAST_REQUESTS=0 starts with them off.
// The drawing thread asks dk_layer_switches once per submission and tells dk_layer_submit the times of each one. The
// counts only grow; dev-archive/build-scripts/dk_ab.py reads them at both ends of a window and divides by the eye pairs.

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <cstdint>
#include <cstdlib>

#include "vr_layer.h"

namespace {

int32_t FromEnv(const char* name, int32_t otherwise) {
  const char* e = std::getenv(name);
  return e && e[0] ? std::atoi(e) : otherwise;
}

constexpr uint32_t kFastRequests = 1u, kLook = 4u, kKeepPages = 8u;
constexpr uint64_t kNsPerUs = 1000u;

int32_t g_fast_requests = FromEnv("DK_LAYER_FAST_REQUESTS", 1);
int32_t g_keep_pages = FromEnv("DK_LAYER_KEEP_PAGES", 1);
int32_t g_look = 0;

// The drawing thread only.
uint32_t g_submits = 0, g_requests = 0, g_requests_fast = 0, g_pages = 0, g_pages_same = 0, g_caught = 0, g_missed = 0;
uint32_t g_wait_us = 0, g_play_us = 0, g_close_us = 0, g_queue_us = 0;
uint64_t g_ns[4] = {};

}  // namespace

namespace dklayer {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("layer.fast_requests", BRIDGE_I32, &g_fast_requests, 1, "1 = the drawing layer answers a request for memory that is already in step without a list and a lock");
  bridge_var("layer.keep_pages", BRIDGE_I32, &g_keep_pages, 1, "1 = the game's memory stays on the card until the game writes to it; 0 = all of it is copied up again every frame");
  bridge_var("layer.missed", BRIDGE_U32, &g_missed, 0, "pages that changed with no write caught (only while layer.look and layer.keep_pages are 1)");
  bridge_var("layer.submits", BRIDGE_U32, &g_submits, 0, "lists given to Direct3D so far");
  bridge_var("layer.requests", BRIDGE_U32, &g_requests, 0, "memory requests so far");
  bridge_var("layer.requests_fast", BRIDGE_U32, &g_requests_fast, 0, "of those, answered the fast way");
  bridge_var("layer.look", BRIDGE_I32, &g_look, 1, "testing: 1 = look at every page copied up to the card; back to 0 writes layer-pages.txt beside the program");
  bridge_var("layer.pages", BRIDGE_U32, &g_pages, 0, "4 KB pages copied up to the card so far");
  bridge_var("layer.pages_same", BRIDGE_U32, &g_pages_same, 0, "of those, pages with the same bytes as at their last copy (only while layer.look is 1)");
  bridge_var("layer.caught", BRIDGE_U32, &g_caught, 0, "writes of the game that were caught so far");
  bridge_var("layer.wait_us", BRIDGE_U32, &g_wait_us, 0, "microseconds spent waiting for new pipelines so far");
  bridge_var("layer.play_us", BRIDGE_U32, &g_play_us, 0, "microseconds spent playing our lists into Direct3D's so far");
  bridge_var("layer.close_us", BRIDGE_U32, &g_close_us, 0, "microseconds spent closing them so far");
  bridge_var("layer.queue_us", BRIDGE_U32, &g_queue_us, 0, "microseconds spent giving them to the card's queue so far");
}

}  // namespace dklayer

extern "C" __declspec(dllexport) uint32_t dk_layer_switches() {
  return (g_fast_requests == 1 ? kFastRequests : 0u) | (g_look == 1 ? kLook : 0u) |
         (g_keep_pages == 1 ? kKeepPages : 0u);
}

extern "C" __declspec(dllexport) void dk_layer_submit(const uint64_t* v, uint32_t n) {
  if (n < 10) return;
  uint32_t* const us[4] = {&g_wait_us, &g_play_us, &g_close_us, &g_queue_us};
  for (int i = 0; i < 4; ++i) {
    g_ns[i] += v[i];
    *us[i] = static_cast<uint32_t>(g_ns[i] / kNsPerUs);
  }
  g_requests += static_cast<uint32_t>(v[4]);
  g_requests_fast += static_cast<uint32_t>(v[5]);
  g_pages += static_cast<uint32_t>(v[6]);
  g_pages_same += static_cast<uint32_t>(v[7]);
  g_caught += static_cast<uint32_t>(v[8]);
  g_missed += static_cast<uint32_t>(v[9]);
  ++g_submits;
}
